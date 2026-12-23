// raye-gamebar: the game bar (Win+G). It runs only while it is on the
// screen; Win+G again closes it.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#include "gamebar.h"
#include "watched.h"

#include <KGlobalAccel>
#include <KLocalizedQmlContext>
#include <KLocalizedString>
#include <LayerShellQt/Window>

#include <QAction>
#include <QApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickWindow>

namespace
{
const QString s_service = QStringLiteral("org.raye.GameBar");
const QString s_path = QStringLiteral("/GameBar");
const QString s_name = QStringLiteral("raye-gamebar");
const QString s_escape = QStringLiteral("close");

// Top of the screen in use, over a full-screen game. The bar
// never takes the keyboard: with "on demand" KWin hands it over at once.
void placeOnScreen(QWindow *window)
{
    if (!QGuiApplication::platformName().startsWith(QLatin1String("wayland")))
        return;
    auto *layer = LayerShellQt::Window::get(window);
    layer->setScope(QStringLiteral("raye-gamebar"));
    layer->setLayer(LayerShellQt::Window::LayerOverlay);
    layer->setAnchors(LayerShellQt::Window::Anchors(LayerShellQt::Window::AnchorTop));
    layer->setMargins(QMargins(0, 24, 0, 0));
    layer->setExclusiveZone(-1);
    layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
    layer->setActivateOnShow(false);
    layer->setWantsToBeOnActiveScreen(true);
}

// Esc closes the bar while the game has the keyboard. The key is taken
// only as long as the bar is open and given back as it closes.
class EscapeKey
{
public:
    explicit EscapeKey(GameBar *bar)
    {
        m_action.setObjectName(s_escape);
        m_action.setText(i18nd("raye_shell_gamebar", "Close the game bar"));
        QObject::connect(&m_action, &QAction::triggered, bar, &GameBar::closeRequested);
        KGlobalAccel::self()->setShortcut(&m_action, {QKeySequence(Qt::Key_Escape)}, KGlobalAccel::NoAutoloading);
    }
    ~EscapeKey() { KGlobalAccel::self()->removeAllShortcuts(&m_action); }

private:
    QAction m_action;
};

// what ~EscapeKey does, for a bar that was killed
void giveEscapeBack(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    auto call = QDBusMessage::createMethodCall(QStringLiteral("org.kde.kglobalaccel"), QStringLiteral("/kglobalaccel"),
                                               QStringLiteral("org.kde.KGlobalAccel"), QStringLiteral("unregister"));
    QDBusConnection::sessionBus().call(call << s_name << s_escape);
}

int runBar(int argc, char **argv)
{
    QApplication app(argc, argv);
    KLocalizedString::setApplicationDomain("raye_shell_gamebar");
    app.setApplicationName(s_name);
    app.setDesktopFileName(QStringLiteral("org.raye.gamebar"));
    app.setApplicationDisplayName(i18nd("raye_shell_gamebar", "Game bar"));
    app.setWindowIcon(QIcon::fromTheme(QStringLiteral("applications-games")));
    app.setQuitOnLastWindowClosed(false);

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (bus.isConnected() && !bus.registerService(s_service)) {
        bus.call(QDBusMessage::createMethodCall(s_service, s_path, s_service, QStringLiteral("activate")));
        return 0;
    }

    GameBar bar;
    bus.registerObject(s_path, &bar, QDBusConnection::ExportScriptableSlots);

    QQmlApplicationEngine engine;
    KLocalization::setupLocalizedContext(&engine);
    engine.setInitialProperties({{QStringLiteral("bar"), QVariant::fromValue(&bar)}});
    engine.loadFromModule("org.raye.shell.gamebar", "Main");
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
    if (!window)
        return 1;
    placeOnScreen(window);
    window->show();
    const EscapeKey escape(&bar);
    return app.exec();
}
} // namespace

int main(int argc, char **argv)
{
    return runWatched([&] { return runBar(argc, argv); }, [&] { giveEscapeBack(argc, argv); });
}
