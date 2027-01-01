// The QML side of org.raye.shell: every component loads without a
// warning, the tokens have the shell's sizes, the curves are Windows' and
// the small helpers (Settings pages, shortcuts, blur shape) check what
// they are given.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "blurbehind.h"
#include "globalshortcut.h"
#include "activeoutput.h"
#include "launcher.h"
#include "motion.h"
#include "processender.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <QElapsedTimer>
#include <QFile>
#include <QRegularExpression>
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QScopeGuard>
#include <QDir>
#include <QProcess>
#include <QStandardPaths>
#include <QSignalSpy>
#include <QTest>

#include <cmath>
#include <unistd.h>

using namespace Qt::StringLiterals;

class TestComponents : public QObject
{
    Q_OBJECT

private:
    QStringList m_warnings;

    // what the blur asked of the compositor, in order
    struct BlurCall {
        QWindow *window;
        bool enable;
        QRegion region;
    };
    static QList<BlurCall> &blurCalls()
    {
        static QList<BlurCall> calls;
        return calls;
    }

    std::unique_ptr<QObject> load(QQmlEngine &engine, const QByteArray &qml)
    {
        QQmlComponent c(&engine);
        c.setData(qml, QUrl(u"file:///test.qml"_s));
        std::unique_ptr<QObject> o(c.create());
        if (!o)
            qWarning() << c.errors();
        return o;
    }

    static void collect(QtMsgType type, const QMessageLogContext &, const QString &msg)
    {
        // what Plasma's dialog window says in a test without a window
        // system; nothing of ours is behind it
        if (msg.startsWith(u"QObject::installEventFilter(): Cannot filter events for objects in a different thread"_s)
            || msg == u"Could not find any platform plugin"_s)
            return;
        if (type != QtDebugMsg && type != QtInfoMsg)
            s_self->m_warnings << msg;
    }
    static inline TestComponents *s_self = nullptr;

    void engineSetup(QQmlEngine &engine)
    {
        engine.addImportPath(QStringLiteral(RAYE_SHELL_QML_DIR));
        engine.addImportPath(QStringLiteral(RAYE_THEME_QML_DIR));
    }

    // WCAG relative luminance and contrast, with alpha laid over `below`
    static QColor over(const QColor &top, const QColor &below)
    {
        const qreal a = top.alphaF();
        return QColor::fromRgbF(top.redF() * a + below.redF() * (1 - a), top.greenF() * a + below.greenF() * (1 - a),
                                top.blueF() * a + below.blueF() * (1 - a));
    }
    static qreal luminance(const QColor &c)
    {
        auto lin = [](qreal v) { return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
        return 0.2126 * lin(c.redF()) + 0.7152 * lin(c.greenF()) + 0.0722 * lin(c.blueF());
    }
    static qreal contrast(const QColor &text, const QColor &background)
    {
        const qreal a = luminance(over(text, background)) + 0.05;
        const qreal b = luminance(background) + 0.05;
        return std::max(a, b) / std::min(a, b);
    }
    // What the taskbar is really painted with: its SVG takes the Window
    // background of the colour scheme of that mode (ColorScheme-Background).
    static QColor panelColour(const QString &mode)
    {
        QFile f(QStringLiteral(RAYE_THEME_QML_DIR "/../colors/Raye") + (mode == u"day"_s ? u"Day"_s : u"Night"_s) + u".colors"_s);
        if (!f.open(QIODevice::ReadOnly))
            return {};
        const QString text = QString::fromUtf8(f.readAll());
        const auto m = QRegularExpression(u"\\[Colors:Window\\][^\\[]*?BackgroundNormal=(\\d+),(\\d+),(\\d+)"_s).match(text);
        return m.hasMatch() ? QColor(m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt()) : QColor();
    }

private Q_SLOTS:
    void initTestCase()
    {
        s_self = this;
    }

    void components_data()
    {
        QTest::addColumn<QByteArray>("qml");
        QTest::newRow("AcrylicSurface") << QByteArray("AcrylicSurface { width: 300; height: 200; focused: true }");
        QTest::newRow("PanelButton") << QByteArray("PanelButton { icon.name: \"raye-eye\"; toolTipText: \"Start\" }");
        QTest::newRow("RayeMenu") << QByteArray("RayeMenu { RayeMenuItem { text: \"Open\"; shortcutText: \"Ctrl+O\" } RayeMenuSeparator {} "
                                                 "RayeMenuItem { text: \"Pinned\"; checkable: true; checked: true } }");
        QTest::newRow("PanelMenu") << QByteArray("PanelMenu { RayeMenuItem { text: \"Task Manager\" } RayeMenuSeparator {} "
                                                  "RayeMenuItem { text: \"Taskbar settings\" } }");
        QTest::newRow("DesktopMenu") << QByteArray("DesktopMenu { desktop: QtObject { property bool canPaste: true } }");
        QTest::newRow("RayeSlider") << QByteArray("RayeSlider { from: 0; to: 100; value: 40 }");
        QTest::newRow("RayeToggleTile") << QByteArray("RayeToggleTile { text: \"Wi-Fi\"; iconName: \"network-wireless\"; split: true; checked: true }");
        QTest::newRow("RayeTooltip") << QByteArray("RayeTooltip { text: \"Search\" }");
        QTest::newRow("GlassPlate") << QByteArray("GlassPlate { width: 60; height: 40; open: true; hovered: true; pointerX: 20 }");
        QTest::newRow("GlassPlate plain") << QByteArray("GlassPlate { width: 60; height: 40; current: true; plain: true; dark: true }");
        QTest::newRow("StartOrb") << QByteArray("StartOrb { hovered: true; Rectangle { anchors.centerIn: parent; width: 16; height: 16 } }");
        QTest::newRow("BarBackground") << QByteArray("BarBackground { width: 400; height: 40; edge: \"left\"; frosted: true }");
    }

    void components()
    {
        QFETCH(QByteArray, qml);
        QQmlEngine engine;
        engineSetup(engine);
        m_warnings.clear();
        const auto old = qInstallMessageHandler(collect);
        auto o = load(engine, "import QtQuick\nimport org.raye.shell\nItem { width: 400; height: 300; " + qml + " }");
        QCoreApplication::processEvents();
        qInstallMessageHandler(old);
        QVERIFY(o);
        QVERIFY2(m_warnings.isEmpty(), qPrintable(m_warnings.join(u'\n')));
    }

    // A menu filled again (a taskbar button's menu, opened for one app
    // then another) holds the new rows only, right away: the old ones
    // made it twice as tall as its content
    void panelMenuRefilled()
    {
        QQmlEngine engine;
        engineSetup(engine);
        auto o = load(engine, "import QtQuick\nimport QtQuick.Window\nimport org.raye.shell\nimport org.raye.ui\n"
                              "Window {\n"
                              "  width: 400; height: 300; visible: true\n"
                              "  property alias menu: m\n"
                              "  Item { id: anchor; y: 250; width: 40; height: 40 }\n"
                              "  function show() { m.open(anchor, 20) }\n"
                              "  PanelMenu { id: m }\n"
                              "  Component { id: row; RayeMenuItem {} }\n"
                              "  Component { id: line; RayeMenuSeparator {} }\n"
                              "  function fill(n) {\n"
                              "    m.clear()\n"
                              "    for (let i = 0; i < n; ++i) {\n"
                              "      m.addItem(row.createObject(null, { text: 'Row ' + i }))\n"
                              "      if (i === 1) m.addItem(line.createObject(null, {}))\n"
                              "    }\n"
                              "  }\n"
                              "  function rows() { return m.rows.length }\n"
                              "}");
        QVERIFY(o);
        auto *menu = o->property("menu").value<QObject *>();
        QVERIFY(menu);
        auto rows = [&] {
            QVariant n;
            QMetaObject::invokeMethod(o.get(), "rows", Q_RETURN_ARG(QVariant, n));
            return n.toInt();
        };
        auto openWith = [&](int n) {
            QMetaObject::invokeMethod(menu, "close");
            QMetaObject::invokeMethod(o.get(), "fill", Q_ARG(QVariant, n));
            QMetaObject::invokeMethod(o.get(), "show");
        };
        auto height = [&] { return menu->property("contentHeight").toReal(); };
        openWith(3);
        QCOMPARE(rows(), 4);
        openWith(7);
        QCOMPARE(rows(), 8);
        QTRY_VERIFY(height() > 200);
        QTest::qWait(100);
        const qreal seven = height();
        // what JumpList does: clear and fill in one go, then open; the rows
        // measured for the opening are the new ones only
        openWith(3);
        QCOMPARE(rows(), 4);
        QTRY_VERIFY(height() < seven);
        QTest::qWait(100);
        const qreal three = height();
        // the same three rows in a menu that held nothing before
        openWith(0);
        QCoreApplication::processEvents();
        openWith(3);
        QTest::qWait(100);
        QCOMPARE(height(), three);
        QMetaObject::invokeMethod(menu, "close");
    }

    // The window has its rows' height when it is shown, not a moment later:
    // in a look without menu padding (Blocks) it was shown 0 pixels high,
    // which Wayland ends the whole shell for
    void panelMenuHasItsHeightWhenShown()
    {
        QQmlEngine engine;
        engineSetup(engine);
        auto o = load(engine, "import QtQuick\nimport QtQuick.Window\nimport org.raye.shell\nimport org.raye.ui\n"
                              "Window {\n"
                              "  width: 400; height: 300; visible: true\n"
                              "  property alias menu: m\n"
                              "  property real rowHeight: 0\n"
                              "  Item { id: anchor; y: 250; width: 40; height: 40 }\n"
                              "  PanelMenu { id: m }\n"
                              "  Component { id: row; RayeMenuItem {} }\n"
                              "  function show(n) {\n"
                              "    m.clear()\n"
                              "    for (let i = 0; i < n; ++i) {\n"
                              "      const r = row.createObject(null, { text: 'Row ' + i })\n"
                              "      rowHeight = r.implicitHeight\n"
                              "      m.addItem(r)\n"
                              "    }\n"
                              "    m.open(anchor, 20)\n"
                              "  }\n"
                              "}");
        QVERIFY(o);
        auto *menu = o->property("menu").value<QObject *>();
        QVERIFY(menu);
        for (const int n : {3, 7, 2}) {
            QMetaObject::invokeMethod(o.get(), "show", Q_ARG(QVariant, n));
            // no event loop in between: this is what the window is shown with
            const qreal row = o->property("rowHeight").toReal();
            QVERIFY(row > 0);
            const qreal shown = menu->property("contentHeight").toReal();
            QVERIFY2(shown >= n * row, qPrintable(u"%1 rows of %2 in %3"_s.arg(n).arg(row).arg(shown)));
            QTest::qWait(100);
            QCOMPARE(menu->property("contentHeight").toReal(), shown);
            QMetaObject::invokeMethod(menu, "close");
        }
    }

    // Down and Up go from row to row, past separators and disabled rows and
    // round the ends; Return does what the row says
    void panelMenuKeys()
    {
        QQmlEngine engine;
        engineSetup(engine);
        auto o = load(engine, "import QtQuick\nimport QtQuick.Window\nimport org.raye.shell\nimport org.raye.ui\n"
                              "Window {\n"
                              "  width: 400; height: 300; visible: true\n"
                              "  property alias menu: m\n"
                              "  property string chosen\n"
                              "  Item { id: anchor; y: 250; width: 40; height: 40 }\n"
                              "  function show() { m.open(anchor, 20) }\n"
                              "  PanelMenu { id: m\n"
                              "    RayeMenuItem { text: 'A'; onTriggered: chosen = text }\n"
                              "    RayeMenuSeparator {}\n"
                              "    RayeMenuItem { text: 'B'; enabled: false }\n"
                              "    RayeMenuItem { text: 'C'; onTriggered: chosen = text }\n"
                              "  }\n"
                              "}");
        QVERIFY(o);
        auto *menu = o->property("menu").value<QObject *>();
        QVERIFY(menu);
        QMetaObject::invokeMethod(o.get(), "show");
        auto *dialog = menu->findChild<QWindow *>();
        QVERIFY(dialog);
        QTRY_VERIFY(dialog->isActive());
        const auto after = [&](Qt::Key key) {
            QTest::keyClick(dialog, key);
            return menu->property("currentIndex").toInt();
        };
        QCOMPARE(after(Qt::Key_Down), 0);
        QCOMPARE(after(Qt::Key_Down), 3);
        QCOMPARE(after(Qt::Key_Down), 0);
        QCOMPARE(after(Qt::Key_Up), 3);
        QCOMPARE(after(Qt::Key_Home), 0);
        QCOMPARE(after(Qt::Key_End), 3);
        QTest::keyClick(dialog, Qt::Key_Return);
        QCOMPARE(o->property("chosen").toString(), u"C"_s);
        QTRY_VERIFY(!menu->property("opened").toBool());
    }

    // A screen given to QML stays Qt's: the garbage collector used to delete
    // it, and the shell crashed at the next thing done with a screen
    void theScreenIsNotGarbage()
    {
        QPointer<QScreen> screen = QGuiApplication::primaryScreen();
        QVERIFY(screen);
        QQmlEngine engine;
        engineSetup(engine);
        auto o = load(engine, "import QtQuick\nimport org.raye.shell\n"
                              "Item { function ask() { return ActiveOutput.screen().name !== undefined } }");
        QVERIFY(o);
        QVariant answered;
        QMetaObject::invokeMethod(o.get(), "ask", Q_RETURN_ARG(QVariant, answered));
        QVERIFY(answered.toBool());
        QCOMPARE(QJSEngine::objectOwnership(screen), QJSEngine::CppOwnership);
        engine.collectGarbage();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QVERIFY(screen);
    }

    // Opened at the pointer: its corner there, on the other side of the
    // point where the screen ends
    void panelMenuAtAPoint()
    {
        QQmlEngine engine;
        engineSetup(engine);
        auto o = load(engine, "import QtQuick\nimport QtQuick.Window\nimport org.raye.shell\n"
                              "Window {\n"
                              "  width: 800; height: 800; visible: true\n"
                              "  property alias menu: m\n"
                              "  Item { id: desk; anchors.fill: parent }\n"
                              "  function show(x, y) { m.openAt(desk, x, y) }\n"
                              "  PanelMenu { id: m; RayeMenuItem { text: 'A' } RayeMenuItem { text: 'B' } }\n"
                              "}");
        QVERIFY(o);
        auto *desk = qobject_cast<QWindow *>(o.get());
        auto *menu = o->property("menu").value<QObject *>();
        QVERIFY(desk && menu);
        auto *dialog = menu->findChild<QWindow *>();
        QVERIFY(dialog);
        const auto at = [&](QPoint global) {
            const QPoint p = desk->mapFromGlobal(global);
            QMetaObject::invokeMethod(menu, "close");
            QMetaObject::invokeMethod(o.get(), "show", Q_ARG(QVariant, p.x()), Q_ARG(QVariant, p.y()));
            return dialog->position();
        };
        QCOMPARE(at({120, 90}), QPoint(120, 90));
        const QRect screen = desk->screen()->availableGeometry();
        const QSize size(menu->property("contentWidth").toInt(), menu->property("contentHeight").toInt());
        const QPoint corner(screen.right() - 5, screen.bottom() - 5);
        QCOMPARE(at(corner), corner - QPoint(size.width(), size.height()));
        QMetaObject::invokeMethod(menu, "close");
    }

    // The menu of the desktop: what it shows, what each row does, and that
    // what a desktop does not offer is not in it
    void desktopMenu()
    {
        QQmlEngine engine;
        engineSetup(engine);
        auto o = load(engine, "import QtQuick\nimport QtQuick.Window\nimport org.raye.shell\n"
                              "Window {\n"
                              "  width: 800; height: 800; visible: true\n"
                              "  property alias menu: m\n"
                              "  property var did: []\n"
                              "  function note(what) { did = did.concat([what]) }\n"
                              "  Item { id: desk; anchors.fill: parent }\n"
                              "  function show() { m.openAt(desk, 10, 10) }\n"
                              "  function rows() { return m.entries().map(r => r.separator ? '-' : r.text) }\n"
                              "  function enabled(text) { return m.entries().find(r => r.text === text).enabled !== false }\n"
                              "  function checked() { return m.entries().filter(r => r.checked).map(r => r.text) }\n"
                              "  function pick(text) { m.pick(m.entries().find(r => r.text === text)) }\n"
                              "  property QtObject full: QtObject {\n"
                              "    property string iconSize: 'medium'; property bool autoArrange: false; property bool showIcons: true\n"
                              "    property string sortBy: 'name'\n"
                              "    property bool canPaste: false; property bool canUndo: true; property string undoText: 'Undo: Rename'\n"
                              "    property var newItems: [{ id: '3', text: 'Folder', icon: 'folder-new' }]\n"
                              "    function refresh() { note('refresh') }\n"
                              "    function paste() { note('paste') }\n"
                              "    function undo() { note('undo') }\n"
                              "    function createNew(id) { note('new ' + id) }\n"
                              "  }\n"
                              "  property QtObject bare: QtObject { function refresh() {} }\n"
                              "  DesktopMenu { id: m; desktop: full }\n"
                              "}");
        QVERIFY(o);
        auto *menu = o->property("menu").value<QObject *>();
        QVERIFY(menu);
        const auto list = [&](const char *f) {
            QVariant v;
            QMetaObject::invokeMethod(o.get(), f, Q_RETURN_ARG(QVariant, v));
            return v.toStringList();
        };
        const auto pick = [&](const QString &text) { QMetaObject::invokeMethod(o.get(), "pick", Q_ARG(QVariant, text)); };
        const auto enabled = [&](const QString &text) {
            QVariant v;
            QMetaObject::invokeMethod(o.get(), "enabled", Q_RETURN_ARG(QVariant, v), Q_ARG(QVariant, text));
            return v.toBool();
        };
        QMetaObject::invokeMethod(o.get(), "show");
        QTRY_VERIFY(menu->property("opened").toBool());
        QCOMPARE(list("rows"), (QStringList{u"View"_s, u"Sort by"_s, u"Refresh"_s, u"-"_s, u"Paste"_s, u"Undo: Rename"_s, u"-"_s,
                                            u"New"_s, u"-"_s, u"Display settings"_s, u"Personalize"_s}));
        QVERIFY(!enabled(u"Paste"_s));
        QVERIFY(enabled(u"Undo: Rename"_s));
        pick(u"Undo: Rename"_s);
        pick(u"Refresh"_s);

        // a level inside takes the menu's place, and stays open
        pick(u"View"_s);
        QTest::qWait(100);
        QVERIFY(menu->property("opened").toBool());
        QCOMPARE(list("rows"), (QStringList{u"View"_s, u"-"_s, u"Large icons"_s, u"Medium icons"_s, u"Small icons"_s, u"-"_s,
                                            u"Auto arrange icons"_s, u"-"_s, u"Show desktop icons"_s}));
        QCOMPARE(list("checked"), (QStringList{u"Medium icons"_s, u"Show desktop icons"_s}));
        auto *full = o->property("full").value<QObject *>();
        pick(u"Large icons"_s);
        pick(u"Auto arrange icons"_s);
        QCOMPARE(full->property("iconSize").toString(), u"large"_s);
        QCOMPARE(full->property("autoArrange").toBool(), true);

        pick(u"View"_s); // the first row goes back
        QCOMPARE(list("rows").first(), u"View"_s);
        QCOMPARE(list("rows").size(), 11);
        pick(u"Sort by"_s);
        pick(u"Item type"_s);
        QCOMPARE(full->property("sortBy").toString(), u"type"_s);
        QMetaObject::invokeMethod(o.get(), "show");
        pick(u"New"_s);
        pick(u"Folder"_s);
        QCOMPARE(o->property("did").toStringList(), (QStringList{u"undo"_s, u"refresh"_s, u"new 3"_s}));

        menu->setProperty("desktop", o->property("bare"));
        QMetaObject::invokeMethod(o.get(), "show");
        QCOMPARE(list("rows"), (QStringList{u"Refresh"_s, u"-"_s, u"Display settings"_s, u"Personalize"_s}));
        QMetaObject::invokeMethod(menu, "close");
    }

    // A row whose label changes after it is added (a translation, a font
    // loaded late) widens the menu instead of being cut
    void panelMenuWidensForLateText()
    {
        QQmlEngine engine;
        engineSetup(engine);
        auto o = load(engine, "import QtQuick\nimport QtQuick.Window\nimport org.raye.shell\nimport org.raye.ui\n"
                              "Window {\n"
                              "  width: 400; height: 300; visible: true\n"
                              "  property alias menu: m\n"
                              "  property alias row: r\n"
                              "  Item { id: anchor; y: 250; width: 40; height: 40 }\n"
                              "  function show() { m.open(anchor, 20) }\n"
                              "  PanelMenu { id: m; RayeMenuItem { id: r; text: 'A' } }\n"
                              "}");
        QVERIFY(o);
        auto *menu = o->property("menu").value<QObject *>();
        auto *row = o->property("row").value<QObject *>();
        QVERIFY(menu && row);
        QMetaObject::invokeMethod(o.get(), "show");
        QTest::qWait(50);
        const qreal before = menu->property("contentWidth").toReal();
        row->setProperty("text", u"Network and internet settings, a long label"_s);
        QTRY_VERIFY(menu->property("contentWidth").toReal() > before);
        QTRY_VERIFY(menu->property("contentWidth").toReal() >= row->property("implicitWidth").toReal());
        auto *dialog = menu->findChild<QWindow *>();
        QVERIFY(dialog);
        QTRY_VERIFY(dialog->width() >= int(menu->property("contentWidth").toReal()));
        QMetaObject::invokeMethod(menu, "close");
    }

    // Two sizes in a row: the first one's resize arrives after the second is
    // asked for. The menu used to answer each with the other, for ever.
    void panelMenuSettlesAfterTwoSizes()
    {
        QQmlEngine engine;
        engineSetup(engine);
        auto o = load(engine, "import QtQuick\nimport QtQuick.Window\nimport org.raye.shell\nimport org.raye.ui\n"
                              "Window {\n"
                              "  width: 400; height: 300; visible: true\n"
                              "  property alias menu: m\n"
                              "  property alias row: r\n"
                              "  Item { id: anchor; y: 250; width: 40; height: 40 }\n"
                              "  function show() { m.open(anchor, 20) }\n"
                              "  PanelMenu { id: m; RayeMenuItem { id: r; text: 'A' } }\n"
                              "}");
        QVERIFY(o);
        auto *menu = o->property("menu").value<QObject *>();
        auto *row = o->property("row").value<QObject *>();
        QVERIFY(menu && row);
        QMetaObject::invokeMethod(o.get(), "show");
        QTest::qWait(100);
        auto *dialog = menu->findChild<QWindow *>();
        QVERIFY(dialog);
        dialog->resize(dialog->width() + 180, dialog->height());
        row->setProperty("text", u"Network and internet settings, a long label"_s);
        dialog->resize(dialog->width() + 40, dialog->height());
        QTest::qWait(300);
        int changes = 0;
        connect(dialog, &QWindow::widthChanged, dialog, [&changes] { ++changes; });
        QTest::qWait(200);
        QCOMPARE(changes, 0);
        QMetaObject::invokeMethod(menu, "close");
    }

    // Plasma's Dialog::focusOutEvent leaves a hideOnWindowDeactivate dialog
    // open when focus moves to any Qt::Popup window in the same process
    // (such as a KDE system tray QMenu); a PanelMenu has no child popup
    // windows of its own and must close as soon as it loses focus.
    void panelMenuClosesOnPopupFocus()
    {
        QQmlEngine engine;
        engineSetup(engine);
        auto o = load(engine, "import QtQuick\nimport QtQuick.Window\nimport org.raye.shell\nimport org.raye.ui\n"
                              "Window {\n"
                              "  width: 400; height: 300; visible: true\n"
                              "  property alias menu: m\n"
                              "  Item { id: anchor; y: 250; width: 40; height: 40 }\n"
                              "  function show() { m.open(anchor, 20) }\n"
                              "  PanelMenu { id: m; RayeMenuItem { text: 'Task Manager' } }\n"
                              "}");
        QVERIFY(o);
        auto *menu = o->property("menu").value<QObject *>();
        QVERIFY(menu);
        QMetaObject::invokeMethod(o.get(), "show");
        auto *dialog = menu->findChild<QQuickWindow *>();
        QVERIFY(dialog);
        QTRY_VERIFY(dialog->isVisible());
        QTRY_VERIFY(dialog->activeFocusItem());

        QWindow otherPopup;
        otherPopup.setFlags(Qt::Popup);
        otherPopup.setGeometry(10, 10, 120, 80);
        otherPopup.show();
        otherPopup.requestActivate();
        QTRY_COMPARE(QGuiApplication::focusWindow(), &otherPopup);

        QTRY_VERIFY(!dialog->isVisible());
        QVERIFY(!menu->property("opened").toBool());
        otherPopup.close();
    }

    // Centered over the taskbar button by default and clamped inside all
    // four screen borders so it never clips off-screen
    void panelMenuCentersAndClampsToScreen()
    {
        QQmlEngine engine;
        engineSetup(engine);
        auto o = load(engine, "import QtQuick\nimport QtQuick.Window\nimport org.raye.shell\nimport org.raye.ui\n"
                              "Window {\n"
                              "  id: win\n"
                              "  x: 0; y: 0; width: Screen.width; height: Screen.height; visible: true\n"
                              "  property alias menu: m\n"
                              "  Item { id: mid; x: Math.round(win.width / 2) - 20; y: win.height - 44; width: 40; height: 40 }\n"
                              "  Item { id: leftEdge; x: 0; y: win.height - 44; width: 40; height: 40 }\n"
                              "  Item { id: rightEdge; x: win.width - 40; y: win.height - 44; width: 40; height: 40 }\n"
                              "  Item { id: topEdge; x: Math.round(win.width / 2) - 20; y: 4; width: 40; height: 40 }\n"
                              "  function openMid() { m.open(mid) }\n"
                              "  function openLeft() { m.open(leftEdge) }\n"
                              "  function openRight() { m.open(rightEdge) }\n"
                              "  function openTop() { m.open(topEdge) }\n"
                              "  function midCentreX() { return mid.mapToGlobal(mid.width / 2, 0).x }\n"
                              "  PanelMenu { id: m; RayeMenuItem { text: 'Adjust date and time' } RayeMenuItem { text: 'Taskbar settings' } }\n"
                              "}");
        QVERIFY(o);
        auto *win = qobject_cast<QQuickWindow *>(o.get());
        auto *menu = o->property("menu").value<QObject *>();
        QVERIFY(win && menu && win->screen());
        auto *dialog = menu->findChild<QQuickWindow *>();
        QVERIFY(dialog);
        const QRect screen = win->screen()->geometry();

        // centred on a middle button
        QMetaObject::invokeMethod(o.get(), "openMid");
        QTRY_VERIFY(dialog->isVisible());
        QVariant midX;
        QMetaObject::invokeMethod(o.get(), "midCentreX", Q_RETURN_ARG(QVariant, midX));
        QTRY_COMPARE(dialog->x(), qRound(midX.toReal() - dialog->width() / 2.0));
        QMetaObject::invokeMethod(menu, "close");

        // clamped to left screen border
        QMetaObject::invokeMethod(o.get(), "openLeft");
        QTRY_VERIFY(dialog->isVisible());
        QTRY_VERIFY(dialog->x() >= screen.x() + 8);
        QMetaObject::invokeMethod(menu, "close");

        // clamped to right screen border
        QMetaObject::invokeMethod(o.get(), "openRight");
        QTRY_VERIFY(dialog->isVisible());
        QTRY_VERIFY(dialog->x() + dialog->width() <= screen.x() + screen.width() - 8);
        QMetaObject::invokeMethod(menu, "close");

        // clamped to top screen border
        QMetaObject::invokeMethod(o.get(), "openTop");
        QTRY_VERIFY(dialog->isVisible());
        QTRY_VERIFY(dialog->y() >= screen.y() + 8);
        QMetaObject::invokeMethod(menu, "close");
    }

    void tokens()
    {
        QQmlEngine engine;
        engineSetup(engine);
        auto o = load(engine, "import QtQuick\nimport org.raye.shell\nQtObject {"
                              " property int b: ShellTokens.buttonSize; property int p: ShellTokens.buttonPitch;"
                              " property int t: ShellTokens.taskbarHeight; property int i: ShellTokens.iconSize;"
                              " property int ps: ShellTokens.pillShort; property int pl: ShellTokens.pillLong;"
                              " property int ph: ShellTokens.pillHeight; property real r: ShellTokens.radiusButton;"
                              " property real f: ShellTokens.radiusFlyout; property int d: ShellTokens.tooltipDelay;"
                              " property real s: ShellTokens.pressScale; property color a: ShellTokens.attention }");
        QVERIFY(o);
        QCOMPARE(o->property("b").toInt(), 40);
        QCOMPARE(o->property("p").toInt(), 44);
        QCOMPARE(o->property("t").toInt(), 48);
        QCOMPARE(o->property("i").toInt(), 24);
        QCOMPARE(o->property("ps").toInt(), 6);
        QCOMPARE(o->property("pl").toInt(), 16);
        QCOMPARE(o->property("ph").toInt(), 3);
        QCOMPARE(o->property("r").toReal(), 4.0);
        QCOMPARE(o->property("f").toReal(), 8.0);
        QCOMPARE(o->property("d").toInt(), 500);
        QCOMPARE(o->property("s").toReal(), 0.9);
        QCOMPARE(o->property("a").value<QColor>(), QColor(u"#e0a458"_s));
    }

    // the Windows 10 look: every corner of the shell is square
    void squareInWindows10()
    {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
        QDir().mkpath(dir);
        QFile f(dir + u"/rayeshellrc"_s);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write("[Appearance]\nLook=windows10\n");
        f.close();
        auto removeFile = qScopeGuard([&] { QFile::remove(f.fileName()); });
        QQmlEngine engine;
        engineSetup(engine);
        auto o = load(engine, "import QtQuick\nimport org.raye.shell\nQtObject {"
                              " property real r: ShellTokens.radiusButton; property real f: ShellTokens.radiusFlyout;"
                              " property real t: ShellTokens.radiusTooltip; property bool w: ShellTokens.windows10 }");
        QVERIFY(o);
        QVERIFY(o->property("w").toBool());
        QCOMPARE(o->property("r").toReal(), 0.0);
        QCOMPARE(o->property("f").toReal(), 0.0);
        QCOMPARE(o->property("t").toReal(), 0.0);
    }

    // the Windows 7 look: small corners, blue glass with a light line
    // inside a dark rim, and a wider strip to show the desktop
    void glassInWindows7()
    {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
        QDir().mkpath(dir);
        QFile f(dir + u"/rayeshellrc"_s);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write("[Appearance]\nLook=windows7\n");
        f.close();
        auto removeFile = qScopeGuard([&] { QFile::remove(f.fileName()); });
        QQmlEngine engine;
        engineSetup(engine);
        auto o = load(engine, "import QtQuick\nimport org.raye.shell\nItem { width: 300; height: 200;"
                              " property real r: ShellTokens.radiusButton; property real f: ShellTokens.radiusFlyout;"
                              " property bool w: ShellTokens.windows7; property bool ten: ShellTokens.windows10;"
                              " property int strip: ShellTokens.showDesktopWidth;"
                              " property color solid: ShellTokens.acrylicSolid; property color glass: ShellTokens.acrylic;"
                              " property color ink: ShellTokens.text;"
                              " property color barInk: ShellTokens.taskbarText;"
                              " AcrylicSurface { anchors.fill: parent }"
                              " BarBackground { width: 300; height: 40; frosted: false } }");
        QVERIFY(o);
        QVERIFY(o->property("w").toBool());
        // the bar without anything showing through: still blue and glossy
        auto *shade = o->findChild<QQuickItem *>(u"barShade"_s);
        auto *gloss = o->findChild<QQuickItem *>(u"barGloss"_s);
        QVERIFY(shade && gloss);
        QVERIFY(gloss->isVisible());
        const QColor bar = shade->property("color").value<QColor>();
        QCOMPARE(bar.alpha(), 255);
        QVERIFY(bar.blue() > bar.red() + 25);
        QVERIFY2(contrast(o->property("barInk").value<QColor>(), bar) >= 4.5, "text on the opaque glass bar");
        QVERIFY(!o->property("ten").toBool());
        QCOMPARE(o->property("r").toReal(), 3.0);
        QCOMPARE(o->property("f").toReal(), 6.0);
        QCOMPARE(o->property("strip").toInt(), 15);
        const QColor solid = o->property("solid").value<QColor>();
        const QColor glass = o->property("glass").value<QColor>();
        QCOMPARE(solid.alpha(), 255);
        QVERIFY(glass.alpha() < 255);
        // more blue than red, in both modes
        QVERIFY(solid.blue() > solid.red());
        QVERIFY(glass.blue() > glass.red());
        // text stays readable on the plain version
        QVERIFY2(contrast(o->property("ink").value<QColor>(), solid) >= 4.5, "text on the plain glass");
        auto *edge = o->findChild<QQuickItem *>(u"acrylicGlassEdge"_s);
        QVERIFY(edge);
        QVERIFY(edge->isVisible());
    }

    // the tiles and sliders of quick settings: glossy keys in the Windows 7
    // look, flat as ever without a look that has them
    void keysOfTheLook_data()
    {
        QTest::addColumn<QByteArray>("look");
        QTest::addColumn<bool>("glossy");
        QTest::newRow("windows7") << QByteArray("windows7") << true;
        QTest::newRow("windows10") << QByteArray("windows10") << false;
        QTest::newRow("windows11") << QByteArray("windows11") << false;
    }
    void keysOfTheLook()
    {
        QFETCH(QByteArray, look);
        QFETCH(bool, glossy);
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
        const QString looks = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/raye/looks/windows7"_s;
        QVERIFY(QDir().mkpath(dir) && QDir().mkpath(looks));
        QFile f(dir + u"/rayeshellrc"_s);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write("[Appearance]\nLook=" + look + "\n");
        f.close();
        const QString own = looks + u"/look.json"_s;
        QFile::remove(own);
        QVERIFY(QFile::copy(QStringLiteral(RAYE_THEME_QML_DIR "/../looks/windows7/look.json"), own));
        auto removeFiles = qScopeGuard([&] { QFile::remove(f.fileName()); QFile::remove(own); });
        QQmlEngine engine;
        engineSetup(engine);
        auto o = load(engine, "import QtQuick\nimport org.raye.shell\nItem { width: 300; height: 200;"
                              " RayeToggleTile { objectName: 'on'; text: 'Wi-Fi'; checked: true }"
                              " RayeToggleTile { objectName: 'off'; text: 'Night light' }"
                              " RayeSlider { from: 0; to: 100; value: 40 } }");
        QVERIFY(o);
        for (const auto &name : {u"on"_s, u"off"_s}) {
            auto *tile = o->findChild<QQuickItem *>(name);
            QVERIFY(tile);
            auto *key = tile->findChild<QQuickItem *>(u"tileKey"_s);
            QCOMPARE(key != nullptr, glossy);
            QVERIFY(!key || key->isVisible());
        }
        QCOMPARE(o->findChild<QQuickItem *>(u"sliderKey"_s) != nullptr, glossy);
    }

    void textContrast_data()
    {
        QTest::addColumn<QString>("mode");
        QTest::newRow("night") << u"night"_s;
        QTest::newRow("day") << u"day"_s;
    }

    // Every text of the shell reads at 4.5:1 or better on what it sits
    // on, in Raye Night and in Raye Day: the clock, the search box and the
    // labels on the taskbar, and the words in the flyouts and toasts.
    void textContrast()
    {
        QFETCH(QString, mode);
        QQmlEngine engine;
        engineSetup(engine);
        auto o = load(engine, "import QtQuick\nimport org.raye.ui\nimport org.raye.shell\nQtObject {"
                              " function colours(mode) { Tokens.forceMode = mode; return {"
                              " taskbarSolid: ShellTokens.taskbarSolid, taskbarText: ShellTokens.taskbarText,"
                              " text: ShellTokens.text, textSecondary: ShellTokens.textSecondary,"
                              " acrylic: ShellTokens.acrylicSolid, tile: ShellTokens.tileFill, page: Tokens.bgBase, tooltip: ShellTokens.tooltip,"
                              " accent: ShellTokens.accent, textOnAccent: ShellTokens.textOnAccent } } }");
        QVERIFY(o);
        QVariant v;
        QMetaObject::invokeMethod(o.get(), "colours", Q_RETURN_ARG(QVariant, v), Q_ARG(QVariant, mode));
        const QVariantMap c = v.toMap();
        auto col = [&](const char *key) { return c.value(QString::fromLatin1(key)).value<QColor>(); };

        // at night a flyout stands out from the window under it by its shade
        // (by day both are nearly white, the outline and the shadow do it)
        const qreal step = std::abs(luminance(col("acrylic")) - luminance(col("page")));
        QVERIFY2(mode == u"day"_s || step >= 0.01, qPrintable(u"flyout %1 on a window %2"_s.arg(col("acrylic").name(), col("page").name())));

        const QColor panel = panelColour(mode);
        QVERIFY(panel.isValid());
        // the shell picks its taskbar text from the shade it thinks the
        // taskbar has: that shade must be the one on the screen
        const auto taskbar = col("taskbarSolid");
        QVERIFY2(std::abs(luminance(taskbar) - luminance(panel)) < 0.1,
                 qPrintable(u"taskbar token %1, taskbar drawn %2"_s.arg(taskbar.name(), panel.name())));

        struct Pair { const char *what; QColor text; QColor background; };
        QColor dim = col("taskbarText");
        dim.setAlphaF(0.72);
        const Pair pairs[] = {
            {"clock and taskbar labels", col("taskbarText"), panel},
            {"search box words", dim, panel},
            {"flyout text", col("text"), col("acrylic")},
            {"flyout secondary text", col("textSecondary"), col("acrylic")},
            {"tooltip", col("text"), col("tooltip")},
            {"name on a tile", col("text"), col("tile")},
            {"text on the accent", col("textOnAccent"), col("accent")},
        };
        for (const Pair &p : pairs) {
            const qreal ratio = contrast(p.text, p.background);
            QVERIFY2(ratio >= 4.5, qPrintable(u"%1: %2 on %3 is %4:1"_s.arg(QString::fromLatin1(p.what), p.text.name(QColor::HexArgb),
                                                                         p.background.name(), QString::number(ratio, 'f', 2))));
        }
    }

    void panelButtonAndTooltip()
    {
        QQmlEngine engine;
        engineSetup(engine);
        auto o = load(engine, "import QtQuick\nimport org.raye.shell\nItem { property alias b: btn; property alias t: tip;"
                              " PanelButton { id: btn } RayeTooltip { id: tip } }");
        QVERIFY(o);
        auto *b = o->property("b").value<QQuickItem *>();
        QVERIFY(b);
        QCOMPARE(b->implicitWidth(), 40.0);
        QCOMPARE(b->implicitHeight(), 40.0);
        QCOMPARE(o->property("t").value<QObject *>()->property("delay").toInt(), 500);
    }

    void motion()
    {
        for (const QEasingCurve &c : {Motion::entrance(), Motion::exit(), Motion::pointToPoint()}) {
            QCOMPARE(c.type(), QEasingCurve::BezierSpline);
            QCOMPARE(c.valueForProgress(0.0), 0.0);
            QVERIFY(qAbs(c.valueForProgress(1.0) - 1.0) < 1e-6);
        }
        // entrance decelerates hard, exit accelerates hard (the values
        // of cubic-bezier(0,0,0,1) at 0.25 and (1,0,1,1) at 0.75)
        QVERIFY(qAbs(Motion::entrance().valueForProgress(0.25) - 0.69) < 0.02);
        QVERIFY(qAbs(Motion::exit().valueForProgress(0.75) - 0.31) < 0.02);
        QVERIFY(Motion::pointToPoint().valueForProgress(0.5) > 0.5);
        // and QML can put them on an animation as they are
        QQmlEngine engine;
        engineSetup(engine);
        auto o = load(engine, "import QtQuick\nimport org.raye.shell\nNumberAnimation { easing: Motion.entrance }");
        QVERIFY(o);
        QCOMPARE(o->property("easing").value<QEasingCurve>().type(), QEasingCurve::BezierSpline);
    }

    void activeOutput()
    {
        // KWin names the screen in use; an unknown or missing name keeps the fallback
        const QStringList names{u"eDP-1"_s, u"HDMI-A-1"_s};
        QCOMPARE(ActiveOutputLogic::pick(names, u"HDMI-A-1"_s, 0), 1);
        QCOMPARE(ActiveOutputLogic::pick(names, u"eDP-1"_s, 1), 0);
        QCOMPARE(ActiveOutputLogic::pick(names, u"DP-3"_s, 1), 1);
        QCOMPARE(ActiveOutputLogic::pick(names, QString(), 0), 0);
        // no KWin here: the primary screen
        ActiveOutput out;
        QCOMPARE(out.screen(), QGuiApplication::primaryScreen());
        QCOMPARE(out.geometry(), QGuiApplication::primaryScreen()->geometry());
    }

    void endTask()
    {
        // only the user's own processes, never pid 0/1, never as root
        QVERIFY(Launcher::mayEnd(1234, 1000, 1000));
        QVERIFY(!Launcher::mayEnd(1234, 0, 1000));
        QVERIFY(!Launcher::mayEnd(1234, 1001, 1000));
        QVERIFY(!Launcher::mayEnd(1, 1000, 1000));
        QVERIFY(!Launcher::mayEnd(0, 1000, 1000));
        QVERIFY(!Launcher::mayEnd(1234, 0, 0));
        Launcher l;
        QVERIFY(!l.endProcess(1));
        QVERIFY(!l.endProcess(QCoreApplication::applicationPid()));
        QVERIFY(!l.endProcess(-5));
    }

    // the app is asked first and gets to save; one that does not listen is
    // stopped after a while, or at once when it is chosen again
    void endTaskAsksFirst_data()
    {
        QTest::addColumn<QString>("script");
        QTest::addColumn<int>("grace");
        QTest::addColumn<bool>("twice");
        QTest::addColumn<bool>("saved");
        const QString deaf = u"trap '' TERM; echo ready; while :; do sleep 0.1; done"_s;
        QTest::newRow("saves and ends") << u"trap 'echo saved; exit 0' TERM; echo ready; while :; do sleep 0.1; done"_s << 20000 << false << true;
        QTest::newRow("does not listen") << deaf << 500 << false << false;
        QTest::newRow("chosen again") << deaf << 20000 << true << false;
    }

    void endTaskAsksFirst()
    {
        QFETCH(QString, script);
        QFETCH(int, grace);
        QFETCH(bool, twice);
        QFETCH(bool, saved);
        QProcess app;
        app.start(u"sh"_s, {u"-c"_s, script});
        QVERIFY(app.waitForReadyRead());
        QCOMPARE(app.readAll().trimmed(), "ready");
        ProcessEnder ender{std::chrono::milliseconds(grace)};
        const qint64 pid = app.processId();
        QVERIFY(ender.end(pid));
        if (!saved) {
            QTest::qWait(200);
            QCOMPARE(app.state(), QProcess::Running);
        }
        if (twice)
            QVERIFY(ender.end(pid));
        QTRY_COMPARE_WITH_TIMEOUT(app.state(), QProcess::NotRunning, 10000);
        QCOMPARE(app.exitStatus(), saved ? QProcess::NormalExit : QProcess::CrashExit);
        QCOMPARE(app.readAll().trimmed(), saved ? QByteArray("saved") : QByteArray());
        // gone: nothing is ended in its place
        QVERIFY(!ender.end(pid));
    }

    void parentOfAProcess()
    {
        QCOMPARE(Launcher::parentOf("4321 (firefox) S 1200 4321 4321 0 -1"), qint64(1200));
        QCOMPARE(Launcher::parentOf("4321 (Web Content) x) S 77 4321"), qint64(77));
        QCOMPARE(Launcher::parentOf(""), qint64(0));
        Launcher l;
        QCOMPARE(l.parentPid(QCoreApplication::applicationPid()), qint64(::getppid()));
        QCOMPARE(l.parentPid(0), qint64(0));
        QCOMPARE(l.parentPid(-5), qint64(0));
    }

    // what the Ctrl+Alt+Del screen starts must be a normal window
    void appsLeaveLayerShellBehind()
    {
        Launcher l;
        qputenv("QT_WAYLAND_SHELL_INTEGRATION", "layer-shell");
        l.launch(u"no.such.app.raye-test.desktop"_s);
        QVERIFY(!qEnvironmentVariableIsSet("QT_WAYLAND_SHELL_INTEGRATION"));

        qputenv("QT_WAYLAND_SHELL_INTEGRATION", "layer-shell");
        l.openUrl(QUrl());
        QVERIFY(!qEnvironmentVariableIsSet("QT_WAYLAND_SHELL_INTEGRATION"));

        // someone's own choice stays
        qputenv("QT_WAYLAND_SHELL_INTEGRATION", "xdg-shell");
        l.launch(u"no.such.app.raye-test.desktop"_s);
        QCOMPARE(qgetenv("QT_WAYLAND_SHELL_INTEGRATION"), QByteArray("xdg-shell"));
        qunsetenv("QT_WAYLAND_SHELL_INTEGRATION");
    }

    void missingAppIsNotInstalled()
    {
        Launcher l;
        QVERIFY(!l.isInstalled(u"org.raye.no-such-app.desktop"_s));
        QVERIFY(!l.isInstalled(u"../x.desktop"_s));
    }

    void settingsPages()
    {
        QVERIFY(Launcher::isPageId(u"system/display"_s));
        QVERIFY(Launcher::isPageId(u"kcm_kscreen"_s));
        QVERIFY(Launcher::isPageId(u"personalization/taskbar"_s));
        QVERIFY(!Launcher::isPageId(u"--help"_s));
        QVERIFY(!Launcher::isPageId(u"../../etc"_s));
        QVERIFY(!Launcher::isPageId(u"a b"_s));
        QVERIFY(!Launcher::isPageId(u"a;reboot"_s));
        QVERIFY(!Launcher::isPageId(QString(200, u'a')));
        QCOMPARE(Launcher::settingsArguments(u"system/display"_s), QStringList({u"--page"_s, u"system/display"_s}));
        QVERIFY(Launcher::settingsArguments(QString()).isEmpty());

        Launcher l;
        QSignalSpy failed(&l, &Launcher::failed);
        QVERIFY(!l.openSettings(u"-x"_s));
        QCOMPARE(failed.count(), 1);
        QVERIFY(!l.launch(u"no.such.app.raye-test.desktop"_s));
        QVERIFY(!l.launch(u"../etc/x.desktop"_s));
        QVERIFY(!l.openUrl(QUrl()));
        QVERIFY(!l.openUrl(QUrl(u"relative/path"_s)));
        QVERIFY(!l.invokeShortcut(u"kwin/../x"_s, u"Overview"_s));
        QVERIFY(!l.invokeShortcut(u"kwin"_s, QString()));
        QVERIFY(Launcher::isComponentName(u"kwin"_s));
        QVERIFY(Launcher::isComponentName(u"org_kde_powerdevil"_s));
    }

    void shortcutWaitsForItsName()
    {
        GlobalShortcut s;
        s.classBegin();
        s.setText(u"Open quick settings"_s);
        s.setSequence(u"Meta+A"_s);
        QVERIFY(!s.isRegistered());
        s.componentComplete();
        // no name: nothing goes to kglobalaccel
        QVERIFY(!s.isRegistered());
        QCOMPARE(s.component(), u"plasmashell"_s);
        QCOMPARE(s.activeSequence(), u"Meta+A"_s);
        s.setComponent(QString());
        QCOMPARE(s.component(), u"plasmashell"_s);
    }

    void shortcutHoldsSeveralKeys()
    {
        const auto key = [](const char *text) { return QKeySequence::fromString(QLatin1String(text), QKeySequence::PortableText); };
        QCOMPARE(GlobalShortcut::keysOf(QString()), QList<QKeySequence>());
        QCOMPARE(GlobalShortcut::keysOf(u"Meta+A"_s), QList<QKeySequence>{key("Meta+A")});
        QCOMPARE(GlobalShortcut::keysOf(u"Meta+;"_s), QList<QKeySequence>{key("Meta+;")});
        QCOMPARE(GlobalShortcut::keysOf(u"Meta; Alt+F1"_s), (QList<QKeySequence>{key("Meta"), key("Alt+F1")}));
        QVERIFY(!key("Meta").isEmpty());
    }

    void blurShape()
    {
        const QRegion square = BlurBehind::roundedRegion(QRect(0, 0, 100, 50), 0);
        QCOMPARE(square, QRegion(QRect(0, 0, 100, 50)));
        const QRegion r = BlurBehind::roundedRegion(QRect(10, 20, 100, 50), 8);
        QVERIFY(r.contains(QPoint(60, 45)));
        // the corners are cut, the edges between them are not
        QVERIFY(!r.contains(QPoint(10, 20)));
        QVERIFY(!r.contains(QPoint(109, 69)));
        QVERIFY(r.contains(QPoint(60, 20)));
        QVERIFY(r.contains(QPoint(10, 45)));
        QVERIFY(r.boundingRect() == QRect(10, 20, 100, 50));
        QVERIFY(BlurBehind::roundedRegion(QRect(), 8).isEmpty());
        // a radius bigger than the box is held to half of it
        QCOMPARE(BlurBehind::roundedRegion(QRect(0, 0, 10, 10), 50).boundingRect(), QRect(0, 0, 10, 10));
    }

    // A Plasma dialog without its own background turns the blur off each
    // time it is shown or resized: the blur has to be asked for again
    // after that, or the panel stays see-through over sharp text. What is
    // checked is the call that reaches the compositor, not that apply()
    // ran: apply() can return before it asks for anything.
    void blurIsAskedAgainAfterTheWindowChanges()
    {
        blurCalls().clear();
        BlurBehind::setCompositor(
            [] {
                return true;
            },
            [](QWindow *w, bool on, const QRegion &r) {
                blurCalls().append({w, on, r});
            });
        auto restore = qScopeGuard([] {
            BlurBehind::setCompositor(nullptr, nullptr);
        });

        QQuickWindow window;
        window.resize(200, 100);
        QQuickItem item(window.contentItem());
        item.setSize(QSizeF(100, 50));
        BlurBehind blur;
        blur.setItem(&item);
        const QRegion shape = BlurBehind::roundedRegion(QRect(0, 0, 100, 50), blur.radius());
        auto lastIsBlurOn = [&] {
            const BlurCall &c = blurCalls().constLast();
            return c.window == &window && c.enable && c.region == shape;
        };
        QTRY_VERIFY(!blurCalls().isEmpty());
        QVERIFY(lastIsBlurOn());
        QVERIFY(blur.active());

        for (const QEvent::Type type : {QEvent::Resize, QEvent::Expose, QEvent::Show}) {
            const qsizetype before = blurCalls().size();
            if (type == QEvent::Resize) {
                QResizeEvent e(QSize(300, 150), QSize(200, 100));
                QCoreApplication::sendEvent(&window, &e);
            } else if (type == QEvent::Expose) {
                QExposeEvent e(QRegion(0, 0, 300, 150));
                QCoreApplication::sendEvent(&window, &e);
            } else {
                QShowEvent e;
                QCoreApplication::sendEvent(&window, &e);
            }
            QTRY_VERIFY2(blurCalls().size() > before, qPrintable(u"after event %1"_s.arg(int(type))));
            QVERIFY2(lastIsBlurOn(), qPrintable(u"after event %1"_s.arg(int(type))));
        }

        // a key press changes nothing about the window
        const qsizetype before = blurCalls().size();
        QKeyEvent key(QEvent::KeyPress, Qt::Key_A, Qt::NoModifier);
        QCoreApplication::sendEvent(&window, &key);
        QTest::qWait(50);
        QCOMPARE(blurCalls().size(), before);

        // turned off: the window is told, and the surface draws opaque
        blur.setEnabled(false);
        QTRY_VERIFY(!blurCalls().constLast().enable);
        QCOMPARE(blurCalls().constLast().window, &window);
        QVERIFY(!blur.active());
    }

    // Start and quick settings slide a parent of their acrylic, not the
    // acrylic itself: the blur follows it, or it stays where the slide began
    void blurFollowsASlidingParent()
    {
        blurCalls().clear();
        BlurBehind::setCompositor(
            [] {
                return true;
            },
            [](QWindow *w, bool on, const QRegion &r) {
                blurCalls().append({w, on, r});
            });
        auto restore = qScopeGuard([] {
            BlurBehind::setCompositor(nullptr, nullptr);
        });

        QQuickWindow window;
        window.resize(200, 200);
        QQuickItem slide(window.contentItem());
        slide.setY(40);
        QQuickItem surface(&slide);
        surface.setSize(QSizeF(100, 50));
        BlurBehind blur;
        blur.setItem(&surface);
        QTRY_VERIFY(!blurCalls().isEmpty());
        QCOMPARE(blurCalls().constLast().region.boundingRect(), QRect(0, 40, 100, 50));

        slide.setY(0);
        QTRY_COMPARE(blurCalls().constLast().region.boundingRect(), QRect(0, 0, 100, 50));
        QVERIFY(blurCalls().constLast().enable);
    }

    // The notification centre slides with a Translate, which tells nobody
    // that it moved: the blur stayed 40 px beside the cards (#bugs)
    void blurFollowsATranslate()
    {
        blurCalls().clear();
        BlurBehind::setCompositor(
            [] {
                return true;
            },
            [](QWindow *w, bool on, const QRegion &r) {
                blurCalls().append({w, on, r});
            });
        const auto restore = qScopeGuard([] {
            BlurBehind::setCompositor(nullptr, nullptr);
        });
        QQmlEngine engine;
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            Item {
                id: cards
                property real offset: 40
                property alias surface: surface
                width: 200; height: 200
                transform: Translate { y: cards.offset }
                Behavior on offset { NumberAnimation { duration: 150 } }
                Rectangle { id: surface; width: 100; height: 50 }
            })", QUrl());
        QScopedPointer<QQuickItem> cards(qobject_cast<QQuickItem *>(component.create()));
        QVERIFY2(cards, qPrintable(component.errorString()));
        QQuickWindow window;
        window.resize(200, 200);
        cards->setParentItem(window.contentItem());
        BlurBehind blur;
        blur.setItem(cards->property("surface").value<QQuickItem *>());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_VERIFY(!blurCalls().isEmpty());
        QTRY_COMPARE(blurCalls().constLast().region.boundingRect(), QRect(0, 40, 100, 50));
        cards->setProperty("offset", 0);
        QTRY_COMPARE(blurCalls().constLast().region.boundingRect(), QRect(0, 0, 100, 50));
        QVERIFY(blurCalls().constLast().enable);
        // at rest nothing more is sent, frame after frame
        QTest::qWait(100);
        const int requests = blur.requests();
        const qsizetype calls = blurCalls().size();
        for (int i = 0; i < 5; ++i) {
            window.update();
            QTest::qWait(20);
        }
        QCOMPARE(blur.requests(), requests);
        QCOMPARE(blurCalls().size(), calls);
    }

    // The notification centre is two cards in one window, each with its own
    // acrylic. The compositor keeps one blur region per window, so each
    // card asking for its own shape threw the other's away: the upper card
    // was left see-through over sharp text. Both shapes go in one region.
    void twoSurfacesInOneWindowAreBothBlurred()
    {
        blurCalls().clear();
        BlurBehind::setCompositor(
            [] {
                return true;
            },
            [](QWindow *w, bool on, const QRegion &r) {
                blurCalls().append({w, on, r});
            });
        auto restore = qScopeGuard([] {
            BlurBehind::setCompositor(nullptr, nullptr);
        });

        QQuickWindow window;
        window.resize(200, 200);
        QQuickItem top(window.contentItem());
        top.setSize(QSizeF(100, 50));
        QQuickItem bottom(window.contentItem());
        bottom.setPosition(QPointF(0, 60));
        bottom.setSize(QSizeF(100, 80));
        BlurBehind topBlur;
        topBlur.setItem(&top);
        BlurBehind bottomBlur;
        bottomBlur.setItem(&bottom);
        const QRegion topShape = BlurBehind::roundedRegion(QRect(0, 0, 100, 50), topBlur.radius());
        const QRegion bottomShape = BlurBehind::roundedRegion(QRect(0, 60, 100, 80), bottomBlur.radius());

        QTRY_VERIFY(topBlur.active() && bottomBlur.active());
        QTest::qWait(20);
        QCOMPARE(blurCalls().constLast().window, &window);
        QVERIFY(blurCalls().constLast().enable);
        QCOMPARE(blurCalls().constLast().region, topShape + bottomShape);

        // the window shown again: still both
        QExposeEvent e(QRegion(0, 0, 200, 200));
        QCoreApplication::sendEvent(&window, &e);
        QTest::qWait(20);
        QCOMPARE(blurCalls().constLast().region, topShape + bottomShape);

        // one card hidden: only the other one is blurred, the window keeps its blur
        top.setVisible(false);
        QTRY_COMPARE(blurCalls().constLast().region, bottomShape);
        QVERIFY(blurCalls().constLast().enable);
        QVERIFY(!topBlur.active());
        QVERIFY(bottomBlur.active());

        // both gone: the blur is turned off for the window
        bottomBlur.setEnabled(false);
        QTRY_VERIFY(!blurCalls().constLast().enable);
        QCOMPARE(blurCalls().constLast().window, &window);
    }

    // A panel that slides moves its blur on the frame it is drawn in. Left
    // to the next turn of the event loop, the shape went out a frame late
    // and the frost trailed the panel by a few pixels at each step.
    void blurMovesOnTheFrameItIsDrawn()
    {
        blurCalls().clear();
        BlurBehind::setCompositor(
            [] {
                return true;
            },
            [](QWindow *w, bool on, const QRegion &r) {
                blurCalls().append({w, on, r});
            });
        auto restore = qScopeGuard([] {
            BlurBehind::setCompositor(nullptr, nullptr);
        });

        QQuickWindow window;
        window.resize(200, 200);
        QQuickItem slide(window.contentItem());
        slide.setY(40);
        QQuickItem surface(&slide);
        surface.setSize(QSizeF(100, 50));
        BlurBehind blur;
        blur.setItem(&surface);
        QTRY_VERIFY(blur.active());

        slide.setY(12);
        // what QQuickWindow does between moving the items and drawing them
        Q_EMIT window.afterAnimating();
        QCOMPARE(blurCalls().constLast().region.boundingRect(), QRect(0, 12, 100, 50));
    }

    // Nothing is sent again when the shape did not change: a slide used to
    // send the compositor a new region at every frame, also when two moves
    // cancelled out.
    void sameShapeIsNotSentTwice()
    {
        blurCalls().clear();
        BlurBehind::setCompositor(
            [] {
                return true;
            },
            [](QWindow *w, bool on, const QRegion &r) {
                blurCalls().append({w, on, r});
            });
        auto restore = qScopeGuard([] {
            BlurBehind::setCompositor(nullptr, nullptr);
        });

        QQuickWindow window;
        window.resize(200, 200);
        QQuickItem slide(window.contentItem());
        QQuickItem surface(&slide);
        surface.setSize(QSizeF(100, 50));
        BlurBehind blur;
        blur.setItem(&surface);
        QTRY_VERIFY(blur.active());
        QTest::qWait(20);
        const qsizetype before = blurCalls().size();

        slide.setY(10);
        surface.setY(-10);
        QTest::qWait(30);
        QCOMPARE(blurCalls().size(), before);

        slide.setY(20);
        QTRY_COMPARE(blurCalls().size(), before + 1);
    }

    // kdeglobals is read when it changes (KConfigWatcher), never on a move:
    // reading the file at every frame of a slide made menus stutter.
    void aMoveDoesNotReadTheConfigAgain()
    {
        blurCalls().clear();
        BlurBehind::setCompositor(
            [] {
                return true;
            },
            [](QWindow *w, bool on, const QRegion &r) {
                blurCalls().append({w, on, r});
            });
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
        QDir().mkpath(dir);
        QFile globals(dir + u"/kdeglobals"_s);
        auto restore = qScopeGuard([&globals] {
            BlurBehind::setCompositor(nullptr, nullptr);
            globals.remove();
        });

        QQuickWindow window;
        window.resize(200, 200);
        QQuickItem slide(window.contentItem());
        QQuickItem surface(&slide);
        surface.setSize(QSizeF(100, 50));
        BlurBehind blur;
        blur.setItem(&surface);
        QTRY_VERIFY(blur.active());

        // written behind its back, with no change notice
        QVERIFY(globals.open(QIODevice::WriteOnly | QIODevice::Truncate));
        globals.write("[Raye]\nTransparencyEffects=false\n");
        globals.close();

        for (int y = 1; y <= 5; ++y) {
            slide.setY(y * 4);
            QTest::qWait(10);
        }
        QTRY_COMPARE(blurCalls().constLast().region.boundingRect(), QRect(0, 20, 100, 50));
        QVERIFY(blurCalls().constLast().enable);
        QVERIFY(blur.active());
    }

    // along the taskbar the second tooltip comes at once, then after a
    // pause the half second wait is back
    // what a bar or a panel reads before it draws see-through: the
    // compositor can blur and "Transparency effects" is on
    void blurIsAvailable()
    {
        const QString path = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/kdeglobals"_s;
        auto restore = qScopeGuard([&] {
            BlurBehind::setCompositor(nullptr, nullptr);
            QFile::remove(path);
        });
        QFile::remove(path);
        BlurBehind::setCompositor(
            [] {
                return false;
            },
            [](QWindow *, bool, const QRegion &) { });
        {
            BlurBehind none;
            QVERIFY(!none.available());
        }
        BlurBehind::setCompositor(
            [] {
                return true;
            },
            [](QWindow *, bool, const QRegion &) { });
        {
            BlurBehind blur;
            QVERIFY(blur.available());
        }

        // "Transparency effects" turned off in Settings
        QFile globals(path);
        QVERIFY(globals.open(QIODevice::WriteOnly | QIODevice::Truncate));
        globals.write("[Raye]\nTransparencyEffects=false\n");
        globals.close();
        BlurBehind off;
        QVERIFY(!off.available());
    }

    void nextTooltipComesQuickly()
    {
        QQmlEngine engine;
        engineSetup(engine);
        auto o = load(engine, "import QtQuick\nimport org.raye.shell\nWindow { width: 400; height: 300; visible: true;"
                              " property alias a: a; property alias b: b;"
                              " RayeTooltip { id: a; text: \"Start\" } RayeTooltip { id: b; text: \"Search\" } }");
        QVERIFY(o);
        auto *a = o->property("a").value<QObject *>();
        auto *b = o->property("b").value<QObject *>();
        QCOMPARE(a->property("delay").toInt(), 500);
        QElapsedTimer t;
        t.start();
        a->setProperty("visible", true);
        QTRY_VERIFY(a->property("visible").toBool());
        QVERIFY(t.elapsed() >= 400);
        a->setProperty("visible", false);
        QTRY_VERIFY(!a->property("visible").toBool());
        QCOMPARE(b->property("delay").toInt(), 100);
        t.restart();
        b->setProperty("visible", true);
        QTRY_VERIFY(b->property("visible").toBool());
        QVERIFY2(t.elapsed() < 300, qPrintable(QString::number(t.elapsed())));
        b->setProperty("visible", false);
        QTRY_VERIFY(!b->property("visible").toBool());
        QTRY_COMPARE_WITH_TIMEOUT(a->property("delay").toInt(), 500, 2000);
    }

    // "Start" came out as "Star" over "t": the tooltip's window is a whole
    // number of pixels and can be a hair narrower than the text measured.
    // A label that fits under the widest tooltip stays on one line.
    void aShortTooltipNeverWraps()
    {
        QQmlEngine engine;
        engineSetup(engine);
        auto o = load(engine, "import QtQuick\nimport org.raye.shell\nItem { property alias t: tip;"
                              " RayeTooltip { id: tip; text: \"Start\" } }");
        QVERIFY(o);
        auto *tip = o->property("t").value<QObject *>();
        QVERIFY(tip);
        auto *label = tip->property("contentItem").value<QQuickItem *>();
        QVERIFY(label);
        const qreal natural = tip->property("implicitWidth").toReal();
        QCOMPARE(natural, std::ceil(natural));
        // the window rounded down, then one pixel less again
        tip->setProperty("width", std::floor(natural) - 1);
        QCOMPARE(label->property("lineCount").toInt(), 1);
        // a long text still wraps under the widest tooltip
        const QMetaObject *meta = tip->metaObject();
        QVERIFY(meta->property(meta->indexOfProperty("width")).reset(tip));
        tip->setProperty("text", QString(u"word "_s.repeated(60)));
        QVERIFY(label->property("lineCount").toInt() > 1);
    }
};

QTEST_MAIN(TestComponents)
#include "tst_components.moc"
