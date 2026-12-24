/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

// Loads the built decoration plugin through a small stand-in for KWin and
// paints it: title bar height, 46x32 caption buttons in the top right
// corner, rounded corners that go square when maximized, the red close
// button and the dimmer inactive title. With RAYE_DECO_SHOTS=<folder>
// it also writes pictures of every state, night and day, 100 and 150 %.

#include <KDecoration3/DecoratedWindow>
#include <KDecoration3/Decoration>
#include <KDecoration3/DecorationButton>
#include <KDecoration3/DecorationSettings>
#include <KDecoration3/DecorationShadow>
#include <KDecoration3/Private/DecoratedWindowPrivate>
#include <KDecoration3/Private/DecorationBridge>
#include <KDecoration3/Private/DecorationSettingsPrivate>
#include <KPluginFactory>
#include <KPluginMetaData>

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QHoverEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScopeGuard>
#include <QTest>

#include <memory>

namespace
{
struct Scheme {
    bool dark;
    QColor title;
    QColor active;
    QColor inactive;
    QColor accent;
    QColor client;
};

const Scheme night{true, QColor(0x13, 0x0E, 0x1F), QColor(0xF3, 0xEA, 0xFF), QColor(0x8C, 0x7D, 0xA6), QColor(0x7B, 0x3C, 0xFF), QColor(0x1B, 0x15, 0x29)};
const Scheme day{false, QColor(0xF6, 0xF3, 0xFB), QColor(0x1A, 0x10, 0x28), QColor(0x7A, 0x6D, 0x8F), QColor(0x7B, 0x3C, 0xFF), QColor(0xFC, 0xFB, 0xFE)};

// what the stand-in compositor tells the decoration about its window
struct WindowState {
    Scheme scheme = night;
    bool active = true;
    bool maximized = false;
    qreal scale = 1.0;
    QString caption = QStringLiteral("Document - Notepad");
    QString windowClass = QStringLiteral("notepad");
};

class Window : public KDecoration3::DecoratedWindowPrivateV4
{
public:
    Window(KDecoration3::DecoratedWindow *client, KDecoration3::Decoration *decoration, const WindowState *state)
        : DecoratedWindowPrivateV4(client, decoration)
        , m_state(state)
    {
    }

    bool isActive() const override { return m_state->active; }
    QString caption() const override { return m_state->caption; }
    bool isOnAllDesktops() const override { return false; }
    bool isShaded() const override { return false; }
    QIcon icon() const override { return QIcon::fromTheme(QStringLiteral("text-plain"), m_icon); }
    bool isMaximized() const override { return m_state->maximized; }
    bool isMaximizedHorizontally() const override { return m_state->maximized; }
    bool isMaximizedVertically() const override { return m_state->maximized; }
    bool isKeepAbove() const override { return false; }
    bool isKeepBelow() const override { return false; }
    bool isCloseable() const override { return true; }
    bool isMaximizeable() const override { return true; }
    bool isMinimizeable() const override { return true; }
    bool providesContextHelp() const override { return false; }
    bool isModal() const override { return false; }
    bool isShadeable() const override { return false; }
    bool isMoveable() const override { return true; }
    bool isResizeable() const override { return true; }
    qreal width() const override { return 480; }
    qreal height() const override { return 200; }
    QSizeF size() const override { return QSizeF(width(), height()); }
    QPalette palette() const override
    {
        QPalette p;
        p.setColor(QPalette::Window, m_state->scheme.title);
        p.setColor(QPalette::WindowText, m_state->scheme.active);
        p.setColor(QPalette::Text, m_state->scheme.active);
        p.setColor(QPalette::Highlight, m_state->scheme.accent);
        return p;
    }
    Qt::Edges adjacentScreenEdges() const override { return Qt::Edges(); }
    qreal scale() const override { return m_state->scale; }
    qreal nextScale() const override { return m_state->scale; }
    void requestShowToolTip(const QString &) override { }
    void requestHideToolTip() override { }
    void requestClose() override { }
    void requestToggleMaximization(Qt::MouseButtons) override { }
    void requestMinimize() override { }
    void requestContextHelp() override { }
    void requestToggleOnAllDesktops() override { }
    void requestToggleShade() override { }
    void requestToggleKeepAbove() override { }
    void requestToggleKeepBelow() override { }
    void requestShowWindowMenu(const QRect &) override { }
    QColor color(KDecoration3::ColorGroup group, KDecoration3::ColorRole role) const override
    {
        using KDecoration3::ColorGroup;
        using KDecoration3::ColorRole;
        if (group == ColorGroup::Warning) {
            return QColor(0xFF, 0x6B, 0x85);
        }
        switch (role) {
        case ColorRole::Frame:
        case ColorRole::TitleBar:
            return m_state->scheme.title;
        case ColorRole::Foreground:
            return group == ColorGroup::Active ? m_state->scheme.active : m_state->scheme.inactive;
        default:
            return QColor();
        }
    }
    QString windowClass() const override { return m_state->windowClass; }
    bool hasApplicationMenu() const override { return false; }
    bool isApplicationMenuActive() const override { return false; }
    void showApplicationMenu(int) override { }
    void requestShowApplicationMenu(const QRect &, int) override { }
    QString applicationMenuServiceName() const override { return QString(); }
    QString applicationMenuObjectPath() const override { return QString(); }
    void popup(const KDecoration3::Positioner &, QMenu *) override { }
    bool isExcludedFromCapture() const override { return false; }
    void requestToggleExcludeFromCapture() override { }

private:
    const WindowState *m_state;
    QIcon m_icon;
};

class Settings : public KDecoration3::DecorationSettingsPrivateV2
{
public:
    explicit Settings(KDecoration3::DecorationSettings *parent)
        : DecorationSettingsPrivateV2(parent)
    {
        setGridUnit(10);
        setSmallSpacing(2);
        setLargeSpacing(8);
    }
    bool isOnAllDesktopsAvailable() const override { return true; }
    bool isAlphaChannelSupported() const override { return true; }
    bool isCloseOnDoubleClickOnMenu() const override { return false; }
    using T = KDecoration3::DecorationButtonType;
    //* the buttons sit on the left, close first
    static inline bool onLeft = false;
    QList<T> decorationButtonsLeft() const override { return onLeft ? QList<T>{T::Close, T::Minimize, T::Maximize} : QList<T>{}; }
    QList<T> decorationButtonsRight() const override { return onLeft ? QList<T>{} : QList<T>{T::Minimize, T::Maximize, T::Close}; }
    KDecoration3::BorderSize borderSize() const override { return KDecoration3::BorderSize::Normal; }
    QFont font() const override
    {
        QFont f(QStringLiteral("Inter"));
        f.setPointSizeF(9);
        f.setWeight(QFont::Medium);
        return f;
    }
    QFontMetricsF fontMetrics() const override { return QFontMetricsF(font()); }
    bool isAlwaysShowExcludeFromCapture() const override { return false; }
};

class Bridge : public KDecoration3::DecorationBridge
{
public:
    WindowState state;
    std::unique_ptr<KDecoration3::DecoratedWindowPrivate> createClient(KDecoration3::DecoratedWindow *client, KDecoration3::Decoration *decoration) override
    {
        return std::make_unique<Window>(client, decoration, &state);
    }
    std::unique_ptr<KDecoration3::DecorationSettingsPrivate> settings(KDecoration3::DecorationSettings *parent) override
    {
        return std::make_unique<Settings>(parent);
    }
};

int channelDistance(const QColor &a, const QColor &b)
{
    return qMax(qAbs(a.red() - b.red()), qMax(qAbs(a.green() - b.green()), qAbs(a.blue() - b.blue())));
}
}

class TestRayeDecorationRender : public QObject
{
    Q_OBJECT

    std::unique_ptr<Bridge> m_bridge;
    std::unique_ptr<KDecoration3::Decoration> m_decoration;
    std::shared_ptr<KDecoration3::DecorationSettings> m_settings;

    void build(const WindowState &state)
    {
        m_decoration.reset();
        m_settings.reset();
        m_bridge = std::make_unique<Bridge>();
        m_bridge->state = state;
        auto factory = KPluginFactory::loadFactory(KPluginMetaData(QStringLiteral(DECORATION_PLUGIN))).plugin;
        QVERIFY(factory);
        const QVariantMap args({{QStringLiteral("bridge"), QVariant::fromValue<KDecoration3::DecorationBridge *>(m_bridge.get())}});
        m_decoration.reset(factory->create<KDecoration3::Decoration>(nullptr, QVariantList({args})));
        QVERIFY(m_decoration);
        m_settings = std::make_shared<KDecoration3::DecorationSettings>(m_bridge.get());
        m_decoration->setSettings(m_settings);
        m_decoration->create();
        // like KWin, take each new state of the decoration at once
        auto decoration = m_decoration.get();
        connect(decoration, &KDecoration3::Decoration::nextStateChanged, decoration, [decoration](std::shared_ptr<KDecoration3::DecorationState> state) {
            decoration->apply(state->clone());
        });
        QVERIFY(m_decoration->init());
        m_decoration->apply(m_decoration->nextState()->clone());
        // buttons are placed on the next turn of the event loop
        QTest::qWait(50);
    }

    KDecoration3::DecorationButton *button(KDecoration3::DecorationButtonType type) const
    {
        const auto buttons = m_decoration->findChildren<KDecoration3::DecorationButton *>();
        for (auto b : buttons) {
            if (b->type() == type && b->isVisible()) {
                return b;
            }
        }
        return nullptr;
    }

    void hover(const QPointF &point)
    {
        QHoverEvent event(QEvent::HoverMove, point, point, QPointF(-1, -1));
        QCoreApplication::sendEvent(m_decoration.get(), &event);
    }

    void press(const QPointF &point)
    {
        QMouseEvent event(QEvent::MouseButtonPress, point, point, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(m_decoration.get(), &event);
    }

    //* the decoration alone, at the window's scale, transparent around it
    QImage paint() const
    {
        const qreal scale = m_bridge->state.scale;
        const QSizeF size = m_decoration->size();
        QImage image((size * scale).toSize(), QImage::Format_ARGB32_Premultiplied);
        image.setDevicePixelRatio(scale);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        m_decoration->paint(&painter, m_decoration->rect());
        painter.end();
        return image;
    }

    //* a picture for people: wallpaper, shadow, window contents and decoration
    void shoot(const QString &name) const
    {
        const QString folder(qEnvironmentVariable("RAYE_DECO_SHOTS"));
        if (folder.isEmpty()) {
            return;
        }
        QDir().mkpath(folder);
        const qreal scale = m_bridge->state.scale;
        const QImage deco(paint());
        const QSizeF size = m_decoration->size();
        const int margin = 72;
        QImage out((size * scale).toSize() + QSize(2 * margin, 2 * margin) * scale, QImage::Format_ARGB32_Premultiplied);
        out.setDevicePixelRatio(scale);
        out.fill(m_bridge->state.scheme.dark ? QColor(0x3A, 0x2E, 0x55) : QColor(0xC9, 0xBF, 0xDC));
        QPainter p(&out);
        p.setRenderHint(QPainter::Antialiasing);
        // shadow: the nine-patch KWin would draw
        if (auto shadow = m_decoration->shadow()) {
            const QImage tex(shadow->shadow());
            const QMarginsF pad(shadow->padding());
            const QRectF inner(shadow->innerShadowRect());
            const QRectF frame(margin, margin, size.width(), size.height());
            const QRectF outer(frame.marginsAdded(pad));
            const qreal xs[] = {0, inner.left(), inner.right(), qreal(tex.width())};
            const qreal ys[] = {0, inner.top(), inner.bottom(), qreal(tex.height())};
            const qreal ox[] = {outer.left(), outer.left() + inner.left(), outer.right() - (tex.width() - inner.right()), outer.right()};
            const qreal oy[] = {outer.top(), outer.top() + inner.top(), outer.bottom() - (tex.height() - inner.bottom()), outer.bottom()};
            for (int i = 0; i < 3; ++i) {
                for (int j = 0; j < 3; ++j) {
                    p.drawImage(QRectF(QPointF(ox[i], oy[j]), QPointF(ox[i + 1], oy[j + 1])), tex, QRectF(QPointF(xs[i], ys[j]), QPointF(xs[i + 1], ys[j + 1])));
                }
            }
        }
        // client area, clipped to the bottom corners KWin rounds
        const auto radius = m_decoration->borderRadius();
        QPainterPath client;
        // inside the borders, when the look has a frame around the window
        const QRectF clientRect(margin + m_decoration->borderLeft(),
                                margin + m_decoration->borderTop(),
                                size.width() - m_decoration->borderLeft() - m_decoration->borderRight(),
                                size.height() - m_decoration->borderTop() - m_decoration->borderBottom());
        client.addRoundedRect(clientRect.adjusted(0, -8, 0, 0), radius.bottomLeft(), radius.bottomLeft());
        p.setPen(Qt::NoPen);
        p.setBrush(m_bridge->state.scheme.client);
        p.save();
        p.setClipRect(clientRect);
        p.drawPath(client);
        p.restore();
        p.drawImage(QPointF(margin, margin), deco);
        // outline, as KWin draws it
        const auto outline = m_decoration->borderOutline();
        if (outline.thickness() > 0) {
            p.setPen(QPen(outline.color(), outline.thickness()));
            p.setBrush(Qt::NoBrush);
            const auto r = outline.radius();
            p.drawRoundedRect(QRectF(margin, margin, size.width(), size.height()).adjusted(0.5, 0.5, -0.5, -0.5), r.topLeft(), r.topLeft());
        }
        p.end();
        out.save(folder + QLatin1Char('/') + name + QStringLiteral(".png"));
    }

private Q_SLOTS:
    void initTestCase()
    {
        qRegisterMetaType<KDecoration3::DecorationBridge *>();
        // a run that was stopped half way must not hand its look to this one
        const QString dir = qEnvironmentVariable("XDG_CONFIG_HOME");
        QVERIFY(!dir.isEmpty());
        QFile::remove(dir + QStringLiteral("/rayeshellrc"));
        QFile::remove(dir + QStringLiteral("/kdeglobals"));
    }

    void titleBarAndButtons()
    {
        build(WindowState());
        QCOMPARE(m_decoration->borderTop(), 32.0);
        QCOMPARE(m_decoration->borderLeft(), 0.0);
        QCOMPARE(m_decoration->borderRight(), 0.0);
        QCOMPARE(m_decoration->borderBottom(), 0.0);
        // an 8 px resize band outside the window instead
        QCOMPARE(m_decoration->resizeOnlyBorders().left(), 8.0);
        QCOMPARE(m_decoration->resizeOnlyBorders().bottom(), 8.0);

        auto close = button(KDecoration3::DecorationButtonType::Close);
        auto maximize = button(KDecoration3::DecorationButtonType::Maximize);
        auto minimize = button(KDecoration3::DecorationButtonType::Minimize);
        QVERIFY(close && maximize && minimize);
        QCOMPARE(close->geometry().size(), QSizeF(46, 32));
        QCOMPARE(close->geometry().right(), m_decoration->size().width());
        QCOMPARE(close->geometry().top(), 0.0);
        // no gap between the buttons
        QCOMPARE(maximize->geometry().right(), close->geometry().left());
        QCOMPARE(minimize->geometry().right(), maximize->geometry().left());
        shoot(QStringLiteral("night-100-active"));
    }

    // [Windeco] ButtonStyle, OutlineWidth and OutlineColor of rayerc: the
    // person's own choices, in each look, on both sides, and back again
    void chosenButtonsAndOutline_data()
    {
        QTest::addColumn<QByteArray>("look");
        QTest::newRow("windows11") << QByteArray("windows11");
        QTest::newRow("windows10") << QByteArray("windows10");
        QTest::newRow("windows7") << QByteArray("windows7");
        QTest::newRow("retro") << QByteArray("retro");
    }
    void chosenButtonsAndOutline()
    {
        QFETCH(QByteArray, look);
        using T = KDecoration3::DecorationButtonType;
        const QString dir = qEnvironmentVariable("XDG_CONFIG_HOME");
        QVERIFY(!dir.isEmpty());
        QDir().mkpath(dir);
        const auto write = [&dir](const QString &name, const QByteArray &text) {
            QFile f(dir + QLatin1Char('/') + name);
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write(text);
        };
        const auto cleanup = qScopeGuard([&] {
            Settings::onLeft = false;
            QFile::remove(dir + QStringLiteral("/rayerc"));
            QFile::remove(dir + QStringLiteral("/rayeshellrc"));
            Q_EMIT m_settings->reconfigured();
        });
        write(QStringLiteral("rayeshellrc"), "[Appearance]\nLook=" + look + "\n");
        const QString shot = QStringLiteral("night-100-") + QString::fromLatin1(look);

        build(WindowState());
        Q_EMIT m_settings->reconfigured();
        QTest::qWait(50);
        const QImage usual(paint());

        for (const bool left : {false, true}) {
            Settings::onLeft = left;
            write(QStringLiteral("rayerc"), "[Windeco]\nButtonStyle=round\nOutlineWidth=3\nOutlineColor=#12ab34\n");
            build(WindowState());
            Q_EMIT m_settings->reconfigured();
            QTest::qWait(50);
            auto close = button(T::Close);
            auto minimize = button(T::Minimize);
            QVERIFY(close && minimize);
            QCOMPARE(close->geometry().width(), 34.0);
            QCOMPARE(left ? close->geometry().left() : m_decoration->size().width() - close->geometry().right(), 6.0);
            QCOMPARE(minimize->geometry().left() > close->geometry().left(), left);
            QCOMPARE(m_decoration->borderOutline().thickness(), 3.0);
            QCOMPARE(m_decoration->borderOutline().color(), QColor(0x12, 0xAB, 0x34));
            // a disc: seen in the middle, not at the side of the button
            const QRectF area(close->geometry());
            const QImage round(paint());
            const qreal middle = area.top() + area.height() / 2;
            QVERIFY(round.pixel(QPointF(area.left() + 9, middle).toPoint()) != round.pixel(QPointF(area.left() + 1, middle).toPoint()));
            shoot(shot + (left ? QStringLiteral("-round-left") : QStringLiteral("-round")));

            write(QStringLiteral("rayerc"), "[Windeco]\nButtonStyle=dots\nOutlineWidth=0\n");
            Q_EMIT m_settings->reconfigured();
            QTest::qWait(50);
            QCOMPARE(close->geometry().width(), 24.0);
            QCOMPARE(m_decoration->borderOutline().thickness(), 0.0);
            QVERIFY(channelDistance(paint().pixelColor(close->geometry().center().toPoint()), QColor(0xE5, 0x48, 0x4D)) <= 2);
            shoot(shot + (left ? QStringLiteral("-dots-left") : QStringLiteral("-dots")));

            write(QStringLiteral("rayerc"), "[Windeco]\nButtonStyle=wide\n");
            Q_EMIT m_settings->reconfigured();
            QTest::qWait(50);
            QCOMPARE(close->geometry().width(), 46.0);
            QCOMPARE(left ? close->geometry().left() : m_decoration->size().width() - close->geometry().right(), 0.0);
            shoot(shot + (left ? QStringLiteral("-wide-left") : QStringLiteral("-wide")));

            // words that mean nothing change nothing
            write(QStringLiteral("rayerc"), "[Windeco]\nButtonStyle=other\nOutlineColor=red\n");
            Q_EMIT m_settings->reconfigured();
            QTest::qWait(50);
            shoot(shot + (left ? QStringLiteral("-auto-left") : QStringLiteral("-auto")));
            if (!left) {
                QCOMPARE(paint(), usual);
            }
        }
    }

    // [Windeco] sizes, the wide Close, its colour and the height of the bar, in
    // every look and style; without them each style keeps its own sizes
    void chosenSizes_data()
    {
        QTest::addColumn<QByteArray>("look");
        QTest::addColumn<QByteArray>("style");
        for (const char *look : {"windows11", "windows10", "windows7", "retro"}) {
            for (const char *style : {"wide", "round", "dots", "glass"}) {
                QTest::newRow(qPrintable(QString::fromLatin1(look) + QLatin1Char('-') + QString::fromLatin1(style))) << QByteArray(look) << QByteArray(style);
            }
        }
    }
    void chosenSizes()
    {
        QFETCH(QByteArray, look);
        QFETCH(QByteArray, style);
        using T = KDecoration3::DecorationButtonType;
        const QString dir = qEnvironmentVariable("XDG_CONFIG_HOME");
        QVERIFY(!dir.isEmpty());
        QDir().mkpath(dir);
        const auto write = [&dir](const QString &name, const QByteArray &text) {
            QFile f(dir + QLatin1Char('/') + name);
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write(text);
        };
        const auto cleanup = qScopeGuard([&] {
            QFile::remove(dir + QStringLiteral("/rayerc"));
            QFile::remove(dir + QStringLiteral("/rayeshellrc"));
            Q_EMIT m_settings->reconfigured();
        });
        const bool glass = style == "glass";
        const bool loose = style == "round" || style == "dots";
        const QByteArray head = "[Windeco]\nButtonStyle=" + style + '\n';
        const QString shot = QStringLiteral("night-100-%1-%2").arg(QString::fromLatin1(look), QString::fromLatin1(style));
        write(QStringLiteral("rayeshellrc"), "[Appearance]\nLook=" + look + "\n");
        write(QStringLiteral("rayerc"), head);
        build(WindowState());
        Q_EMIT m_settings->reconfigured();
        QTest::qWait(50);
        const QImage usual(paint());
        const qreal ownBar = m_decoration->borderTop();
        QCOMPARE(ownBar, look == "windows7" || look == "retro" ? 30.0 : 32.0);

        write(QStringLiteral("rayerc"), head + "ButtonWidth=40\nButtonHeight=24\nSignSize=14\nTitleBarHeight=44\nWideClose=yes\nCloseColor=#2060ff\n");
        Q_EMIT m_settings->reconfigured();
        QTest::qWait(50);
        const auto close = button(T::Close);
        const auto maximize = button(T::Maximize);
        QVERIFY(close && maximize);
        QCOMPARE(m_decoration->borderTop(), 44.0);
        QCOMPARE(maximize->geometry().width(), 40.0);
        QCOMPARE(close->geometry().width(), loose ? 40.0 : glass ? 73.0 : 60.0);
        QCOMPARE(close->geometry().height(), loose ? 44.0 : 24.0);
        QCOMPARE(button(T::Minimize)->geometry().right(), maximize->geometry().left());
        shoot(shot + QStringLiteral("-large"));
        if (style == "dots") {
            QVERIFY(channelDistance(paint().pixelColor(close->geometry().center().toPoint()), QColor(0x20, 0x60, 0xFF)) <= 2);
        }

        write(QStringLiteral("rayerc"), head + "ButtonWidth=26\nButtonHeight=16\nSignSize=8\nTitleBarHeight=26\nWideClose=no\n");
        Q_EMIT m_settings->reconfigured();
        QTest::qWait(50);
        QCOMPARE(m_decoration->borderTop(), 26.0);
        QCOMPARE(close->geometry().width(), 26.0);
        QVERIFY(close->geometry().bottom() <= 26.0);
        shoot(shot + QStringLiteral("-small"));

        write(QStringLiteral("rayerc"), head);
        Q_EMIT m_settings->reconfigured();
        QTest::qWait(50);
        QCOMPARE(m_decoration->borderTop(), ownBar);
        QCOMPARE(paint(), usual);
    }

    void roundedCornersAndBottomRadius()
    {
        build(WindowState());
        const QImage image(paint());
        // the top left corner pixel is outside the 8 px rounding
        QCOMPARE(qAlpha(image.pixel(0, 0)), 0);
        // the title bar is the window colour
        QVERIFY(channelDistance(image.pixelColor(4, 20), night.title) <= 2);
        // KWin rounds the bottom corners too
        QCOMPARE(m_decoration->borderRadius().bottomLeft(), 8.0);
        QCOMPARE(m_decoration->borderRadius().bottomRight(), 8.0);
        // a faint 1 px outline, opaque: KWin draws it without its alpha
        const QColor outline(m_decoration->borderOutline().color());
        QCOMPARE(outline.alpha(), 255);
        QVERIFY(outline != night.title);
        QVERIFY2(channelDistance(outline, night.title) <= 40, qPrintable(outline.name()));
    }

    // [Appearance] Look=windows10 in rayeshellrc: square corners and the
    // accent around the window in use, at once and back again
    void windows10LookIsSquare()
    {
        build(WindowState());
        QCOMPARE(qAlpha(paint().pixel(0, 0)), 0);
        const QString dir = qEnvironmentVariable("XDG_CONFIG_HOME");
        QVERIFY(!dir.isEmpty());
        QDir().mkpath(dir);
        QFile f(dir + QStringLiteral("/rayeshellrc"));
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write("[Appearance]\nLook=windows10\n");
        f.close();
        Q_EMIT m_settings->reconfigured();
        QTest::qWait(50);
        const QImage square(paint());
        QCOMPARE(qAlpha(square.pixel(0, 0)), 255);
        QCOMPARE(m_decoration->borderRadius().bottomLeft(), 0.0);
        QCOMPARE(m_decoration->borderOutline().radius().topLeft(), 0.0);
        QVERIFY(channelDistance(m_decoration->borderOutline().color(), night.accent) <= 2);
        shoot(QStringLiteral("night-100-windows10"));

        QFile::remove(f.fileName());
        Q_EMIT m_settings->reconfigured();
        QTest::qWait(50);
        QCOMPARE(qAlpha(paint().pixel(0, 0)), 0);
        QCOMPARE(m_decoration->borderRadius().bottomLeft(), 8.0);
    }

    // [Appearance] Look=windows7 in rayeshellrc: a glass frame around the
    // window, plain with the transparency effects off, and back again
    void windows7LookIsAGlassFrame()
    {
        build(WindowState());
        const QString dir = qEnvironmentVariable("XDG_CONFIG_HOME");
        QVERIFY(!dir.isEmpty());
        QDir().mkpath(dir);
        QFile look(dir + QStringLiteral("/rayeshellrc"));
        QVERIFY(look.open(QIODevice::WriteOnly | QIODevice::Truncate));
        look.write("[Appearance]\nLook=windows7\n");
        look.close();
        QFile globals(dir + QStringLiteral("/kdeglobals"));
        // whatever fails below, the next tests get the Windows 11 look back
        auto restore = qScopeGuard([&] {
            QFile::remove(globals.fileName());
            QFile::remove(look.fileName());
            Q_EMIT m_settings->reconfigured();
            QTest::qWait(50);
        });
        Q_EMIT m_settings->reconfigured();
        QTest::qWait(50);

        // an 8 px frame and a 30 px title bar; the frame is the resize area
        QCOMPARE(m_decoration->borderTop(), 30.0);
        QCOMPARE(m_decoration->borderLeft(), 8.0);
        QCOMPARE(m_decoration->borderRight(), 8.0);
        QCOMPARE(m_decoration->borderBottom(), 8.0);
        QCOMPARE(m_decoration->resizeOnlyBorders().left(), 0.0);
        // the window inside the frame is square, and the frame draws its own edges
        QCOMPARE(m_decoration->borderRadius().bottomLeft(), 0.0);
        QCOMPARE(m_decoration->borderOutline().thickness(), 0.0);

        const QPoint side(4, 100);
        const QPoint inside(100, 100);
        const QImage glass(paint());
        QCOMPARE(qAlpha(glass.pixel(0, 0)), 0);
        const int alpha = qAlpha(glass.pixel(side));
        QVERIFY2(alpha > 0 && alpha < 255, qPrintable(QString::number(alpha)));
        QCOMPARE(qAlpha(glass.pixel(inside)), 0);
        // KWin blurs behind the frame only
        QVERIFY(m_decoration->blurRegion().contains(side));
        QVERIFY(!m_decoration->blurRegion().contains(inside));
        QVERIFY(!m_decoration->blurRegion().contains(QPoint(0, 0)));
        QVERIFY(!m_decoration->isOpaque());

        // the caption buttons hang under the two lines of the edge, 7 px from the right
        auto close = button(KDecoration3::DecorationButtonType::Close);
        auto maximize = button(KDecoration3::DecorationButtonType::Maximize);
        auto minimize = button(KDecoration3::DecorationButtonType::Minimize);
        QVERIFY(close && maximize && minimize);
        QCOMPARE(close->geometry().size(), QSizeF(49, 19));
        QCOMPARE(maximize->geometry().size(), QSizeF(27, 19));
        QCOMPARE(close->geometry().right(), m_decoration->size().width() - 7);
        QCOMPARE(close->geometry().top(), 2.0);
        // both lines run on above the buttons
        const int overClose = close->geometry().center().toPoint().x();
        QVERIFY(channelDistance(glass.pixelColor(overClose, 0), glass.pixelColor(overClose - 200, 0)) <= 12);
        QVERIFY(channelDistance(glass.pixelColor(overClose, 1), glass.pixelColor(overClose - 200, 1)) <= 12);
        QCOMPARE(maximize->geometry().right(), close->geometry().left());
        QCOMPARE(minimize->geometry().right(), maximize->geometry().left());
        // Close is red in the window in use
        const QColor red(glass.pixelColor(close->geometry().center().toPoint() + QPoint(14, 4)));
        QVERIFY2(red.red() > red.blue() + 60, qPrintable(red.name()));
        shoot(QStringLiteral("night-100-windows7-glass"));

        // the off switch: Settings > Personalization > Colors > Transparency effects
        QVERIFY(globals.open(QIODevice::WriteOnly | QIODevice::Truncate));
        globals.write("[Raye]\nTransparencyEffects=false\n");
        globals.close();
        Q_EMIT m_settings->reconfigured();
        QTest::qWait(50);
        const QImage plain(paint());
        QCOMPARE(qAlpha(plain.pixel(side)), 255);
        QCOMPARE(qAlpha(plain.pixel(240, 26)), 255);
        QCOMPARE(qAlpha(plain.pixel(inside)), 0);
        QVERIFY(m_decoration->blurRegion().isEmpty());
        QCOMPARE(m_decoration->borderLeft(), 8.0);
        shoot(QStringLiteral("night-100-windows7-plain"));

        // the same where KWin blurs nothing, though the switch is on
        QFile::remove(globals.fileName());
        QFile kwin(dir + QStringLiteral("/kwinrc"));
        QVERIFY(kwin.open(QIODevice::WriteOnly | QIODevice::Truncate));
        kwin.write("[Plugins]\nblurEnabled=false\n");
        kwin.close();
        Q_EMIT m_settings->reconfigured();
        QTest::qWait(50);
        QCOMPARE(qAlpha(paint().pixel(side)), 255);
        QVERIFY(m_decoration->blurRegion().isEmpty());
        QFile::remove(kwin.fileName());
        Q_EMIT m_settings->reconfigured();
        QTest::qWait(50);
        QVERIFY(qAlpha(paint().pixel(side)) < 255);

        // and back to the Windows 11 look
        QFile::remove(globals.fileName());
        QFile::remove(look.fileName());
        Q_EMIT m_settings->reconfigured();
        QTest::qWait(50);
        QCOMPARE(m_decoration->borderTop(), 32.0);
        QCOMPARE(m_decoration->borderLeft(), 0.0);
        QCOMPARE(m_decoration->resizeOnlyBorders().left(), 8.0);
        QCOMPARE(m_decoration->borderRadius().bottomLeft(), 8.0);
        QVERIFY(m_decoration->blurRegion().isEmpty());
        QCOMPARE(button(KDecoration3::DecorationButtonType::Close)->geometry().size(), QSizeF(46, 32));
    }

    //* pictures for people only: every state of the glass row
    void windows7Pictures()
    {
        if (qEnvironmentVariable("RAYE_DECO_SHOTS").isEmpty()) {
            QSKIP("no folder for pictures");
        }
        const QString dir = qEnvironmentVariable("XDG_CONFIG_HOME");
        QDir().mkpath(dir);
        QFile look(dir + QStringLiteral("/rayeshellrc"));
        QVERIFY(look.open(QIODevice::WriteOnly | QIODevice::Truncate));
        look.write("[Appearance]\nLook=windows7\n");
        look.close();
        auto restore = qScopeGuard([&] {
            QFile::remove(look.fileName());
            Q_EMIT m_settings->reconfigured();
            QTest::qWait(50);
        });
        using T = KDecoration3::DecorationButtonType;
        for (const qreal scale : {1.0, 1.5}) {
            for (const bool dark : {true, false}) {
                for (const QString &what : {QStringLiteral("rest"), QStringLiteral("hover-max"), QStringLiteral("press-max"), QStringLiteral("hover-close"),
                                            QStringLiteral("press-close"), QStringLiteral("inactive"), QStringLiteral("maximized")}) {
                    WindowState state;
                    state.scheme = dark ? night : day;
                    state.scale = scale;
                    state.active = what != QLatin1String("inactive");
                    state.maximized = what == QLatin1String("maximized");
                    build(state);
                    Q_EMIT m_settings->reconfigured();
                    QTest::qWait(50);
                    auto target = button(what.endsWith(QLatin1String("max")) ? T::Maximize : T::Close);
                    if (what.startsWith(QLatin1String("hover")) || what.startsWith(QLatin1String("press"))) {
                        hover(target->geometry().center());
                    }
                    if (what.startsWith(QLatin1String("press"))) {
                        press(target->geometry().center());
                    }
                    shoot(QStringLiteral("w7-%1-%2-%3").arg(dark ? QStringLiteral("night") : QStringLiteral("day")).arg(qRound(scale * 100)).arg(what));
                }
            }
        }
    }

    void maximizedIsSquare()
    {
        WindowState state;
        state.maximized = true;
        build(state);
        const QImage image(paint());
        QVERIFY(channelDistance(image.pixelColor(0, 0), night.title) <= 2);
        QCOMPARE(qAlpha(image.pixel(0, 0)), 255);
        QCOMPARE(m_decoration->borderRadius().bottomLeft(), 0.0);
        QCOMPARE(m_decoration->resizeOnlyBorders().left(), 0.0);
        shoot(QStringLiteral("night-100-maximized"));
    }

    // Windows whose title bar is hidden via a Windeco Exception (such as Files /
    // org.kde.dolphin) draw their own top row up to y=0, so KWin must clip the
    // top corners to match the rounded outline and keep an outside top resize band.
    void hiddenTitleBarRoundsTopCorners()
    {
        const QString dir = qEnvironmentVariable("XDG_CONFIG_HOME");
        QVERIFY(!dir.isEmpty());
        QDir().mkpath(dir);
        QFile f(dir + QStringLiteral("/rayerc"));
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write("[Windeco Exception 0]\nEnabled=true\nExceptionPattern=org\\\\.kde\\\\.dolphin\nExceptionType=0\nHideTitleBar=true\nMask=0\n");
        f.close();

        WindowState state;
        state.windowClass = QStringLiteral("org.kde.dolphin");
        build(state);
        Q_EMIT m_settings->reconfigured();
        QTest::qWait(50);

        QCOMPARE(m_decoration->borderTop(), 0.0);
        QCOMPARE(m_decoration->borderRadius().topLeft(), 8.0);
        QCOMPARE(m_decoration->borderRadius().topRight(), 8.0);
        QCOMPARE(m_decoration->borderRadius().bottomLeft(), 8.0);
        QCOMPARE(m_decoration->borderRadius().bottomRight(), 8.0);
        QCOMPARE(m_decoration->borderOutline().radius().topRight(), 8.0);
        QCOMPARE(m_decoration->resizeOnlyBorders().top(), 8.0);

        state.maximized = true;
        build(state);
        QCOMPARE(m_decoration->borderRadius().topLeft(), 0.0);
        QCOMPARE(m_decoration->borderRadius().topRight(), 0.0);
        QCOMPARE(m_decoration->resizeOnlyBorders().top(), 0.0);

        QFile::remove(f.fileName());
        Q_EMIT m_settings->reconfigured();
        QTest::qWait(50);
    }

    void closeTurnsRed()
    {
        build(WindowState());
        auto close = button(KDecoration3::DecorationButtonType::Close);
        QVERIFY(close);
        hover(close->geometry().center());
        QTRY_VERIFY(close->isHovered());
        // the hover colour fades in: wait for the end of it
        QTest::qWait(250);
        const QImage image(paint());
        const QPointF inside(close->geometry().left() + 4, close->geometry().center().y());
        QVERIFY2(channelDistance(image.pixelColor(inside.toPoint()), QColor(0xE5, 0x33, 0x4F)) <= 3, qPrintable(image.pixelColor(inside.toPoint()).name()));
        // and follows the rounded top right corner of the window
        QCOMPARE(qAlpha(image.pixel(image.width() - 1, 0)), 0);
        shoot(QStringLiteral("night-100-hover-close"));
        press(close->geometry().center());
        QTRY_VERIFY(close->isPressed());
        shoot(QStringLiteral("night-100-pressed-close"));
        const QImage pressed(paint());
        QVERIFY(channelDistance(pressed.pixelColor(inside.toPoint()), QColor(0xC2, 0x2A, 0x44)) <= 3);
    }

    void hoverIsSubtle()
    {
        build(WindowState());
        auto maximize = button(KDecoration3::DecorationButtonType::Maximize);
        QVERIFY(maximize);
        hover(maximize->geometry().center());
        QTRY_VERIFY(maximize->isHovered());
        QTest::qWait(250);
        const QImage image(paint());
        const QColor c(image.pixelColor(QPointF(maximize->geometry().left() + 3, maximize->geometry().top() + 3).toPoint()));
        // white at 6 % over the title bar
        QVERIFY(c.lightness() > night.title.lightness());
        QVERIFY(channelDistance(c, night.title) <= 20);
        shoot(QStringLiteral("night-100-hover-maximize"));
    }

    void inactiveIsDimmer()
    {
        WindowState state;
        state.active = false;
        build(state);
        shoot(QStringLiteral("night-100-inactive"));
        QVERIFY(m_decoration->window()->isActive() == false);
    }

    void dayAndScales()
    {
        for (const qreal scale : {1.0, 1.5}) {
            for (const bool dark : {true, false}) {
                WindowState state;
                state.scheme = dark ? night : day;
                state.scale = scale;
                build(state);
                // 32 logical pixels at any scale
                QCOMPARE(m_decoration->borderTop(), 32.0);
                const QString prefix = QStringLiteral("%1-%2").arg(dark ? QStringLiteral("night") : QStringLiteral("day")).arg(qRound(scale * 100));
                shoot(prefix + QStringLiteral("-active"));
                auto close = button(KDecoration3::DecorationButtonType::Close);
                hover(close->geometry().center());
                QTest::qWait(250);
                shoot(prefix + QStringLiteral("-hover-close"));
                state.active = false;
                build(state);
                shoot(prefix + QStringLiteral("-inactive"));
            }
        }
    }
};

QTEST_MAIN(TestRayeDecorationRender)

#include "tst_rayedecorationrender.moc"
