// raye-whatsnew: a small card that says what is new after an update.
//   raye-whatsnew --after-sign-in   what systemd runs: once per version, if at all
//   raye-whatsnew                   shows it now, whatever was chosen before
#include "card.h"
#include "choices.h"
#include "news.h"
#include "readiness.h"

#include <KLocalizedQmlContext>
#include <KLocalizedString>
#include <LayerShellQt/Window>

#include <QApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>
#include <QEvent>
#include <QFile>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTimer>

#include <chrono>

using namespace std::chrono_literals;

namespace
{
constexpr auto s_lookAgain = 3s;
// after that the desktop is not coming, or nobody is there: next sign-in
constexpr int s_looks = 100;

QDateTime bootTime()
{
    QFile file(QStringLiteral("/proc/uptime"));
    double seconds = 0;
    if (file.open(QIODevice::ReadOnly))
        seconds = file.readAll().split(' ').value(0).toDouble();
    return QDateTime::currentDateTime().addMSecs(-qint64(seconds * 1000));
}

Readiness::Desktop desktopNow()
{
    const QDBusConnection bus = QDBusConnection::sessionBus();
    const auto running = [&bus](const QString &name) {
        return bus.interface() && bus.interface()->isServiceRegistered(name).value();
    };
    Readiness::Desktop now;
    now.shellRunning = running(QStringLiteral("org.kde.plasmashell"));
    now.splashShowing = running(QStringLiteral("org.kde.KSplash"));
    QDBusInterface saver(QStringLiteral("org.freedesktop.ScreenSaver"), QStringLiteral("/ScreenSaver"),
                         QStringLiteral("org.freedesktop.ScreenSaver"), bus);
    saver.setTimeout(2000);
    now.locked = QDBusReply<bool>(saver.call(QStringLiteral("GetActive"))).value();
    return now;
}

class KeyboardOnClick : public QObject
{
public:
    KeyboardOnClick(LayerShellQt::Window *layer, QObject *parent)
        : QObject(parent)
        , m_layer(layer)
    {
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::TouchBegin) {
            m_layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityOnDemand);
            watched->removeEventFilter(this);
        }
        return false;
    }

private:
    LayerShellQt::Window *const m_layer;
};

// Bottom left, above the taskbar wherever it is. Notifications come up at the
// right, so the two never lie on each other. After a sign-in it does not take
// the keyboard. KWin gives it to a surface of this layer as soon as that may
// have it, so the card asks for it only when it is clicked. It lies on the
// desktop, under the windows, so it covers no window a person works in; its
// tour opens windows and comes in front of them.
void placeOnScreen(QQuickWindow *window, const Card *card, bool takesKeyboard)
{
    if (!QGuiApplication::platformName().startsWith(QLatin1String("wayland")))
        return;
    auto *layer = LayerShellQt::Window::get(window);
    layer->setScope(QStringLiteral("raye-whatsnew"));
    layer->setLayer(takesKeyboard ? LayerShellQt::Window::LayerTop : LayerShellQt::Window::LayerBottom);
    layer->setAnchors(LayerShellQt::Window::Anchors(LayerShellQt::Window::AnchorBottom | LayerShellQt::Window::AnchorLeft));
    layer->setKeyboardInteractivity(takesKeyboard ? LayerShellQt::Window::KeyboardInteractivityOnDemand
                                                  : LayerShellQt::Window::KeyboardInteractivityNone);
    layer->setActivateOnShow(takesKeyboard);
    if (takesKeyboard)
        return;
    QObject::connect(card, &Card::toured, layer, [layer] {
        layer->setLayer(LayerShellQt::Window::LayerTop);
    });
    window->installEventFilter(new KeyboardOnClick(layer, window));
}
} // namespace

int main(int argc, char **argv)
{
    const Choices choices(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation));
    const bool afterSignIn = argc > 1 && qstrcmp(argv[1], "--after-sign-in") == 0;
    if (News::points().isEmpty())
        return 0;
    if (afterSignIn) {
        if (choices.isNever() || choices.wasShown(News::version()))
            return 0;
        if (choices.isNewAccount(bootTime()))
            return choices.setShown(News::version()) ? 0 : 1;
    }

    QApplication app(argc, argv);
    KLocalizedString::setApplicationDomain("raye_shell_whatsnew");
    app.setApplicationName(QStringLiteral("raye-whatsnew"));
    // one card at a time
    if (!QDBusConnection::sessionBus().registerService(QStringLiteral("org.raye.WhatsNew")))
        return 0;

    Card card(choices);
    QQmlApplicationEngine engine;
    KLocalization::setupLocalizedContext(&engine);
    const auto show = [&] {
        // Written before it is seen: a card that cannot be remembered would
        // come back at every sign-in, so it is not shown at all.
        if (afterSignIn && !choices.setShown(News::version())) {
            app.exit(1);
            return;
        }
        engine.setInitialProperties({{QStringLiteral("backend"), QVariant::fromValue(&card)}});
        engine.load(QUrl(QStringLiteral("qrc:/raye/whatsnew/Main.qml")));
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        if (!window) {
            app.exit(1);
            return;
        }
        placeOnScreen(window, &card, !afterSignIn);
        window->show();
    };

    QTimer look;
    int looks = 0;
    if (afterSignIn) {
        QObject::connect(&look, &QTimer::timeout, &app, [&] {
            if (Readiness::canShow(desktopNow())) {
                look.stop();
                show();
            } else if (++looks >= s_looks) {
                app.quit();
            }
        });
        look.start(s_lookAgain);
    } else {
        QTimer::singleShot(0, &app, show);
    }
    return app.exec();
}
