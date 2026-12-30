// The taskbar: its decisions (taskbarlogic.js) and the row of buttons
// (TaskBar.qml) run against a stand-in for Plasma's tasks model, with the
// Raye tokens: pinned apps, the indicator of the app in use, badges,
// labels, small buttons, the "..." overflow and what a click does.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include <KLocalizedQmlContext>

#include <functional>

#include <QIcon>
#include <QPixmap>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QRegularExpression>
#include <QJSEngine>
#include <QGuiApplication>
#include <QPointer>
#include <QStyleHints>
#include <QJSValue>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>

using namespace Qt::StringLiterals;

class TestTaskbar : public QObject
{
    Q_OBJECT

private:
    QJSEngine m_js;
    QStringList m_warnings;
    static inline TestTaskbar *s_self = nullptr;

    static void collect(QtMsgType type, const QMessageLogContext &, const QString &msg)
    {
        if (type != QtDebugMsg && type != QtInfoMsg && msg.contains(u"org.raye.taskbar"_s))
            s_self->m_warnings << msg;
    }

    QJSValue call(const char *name, const QJSValueList &args)
    {
        QJSValue f = m_js.globalObject().property(QLatin1String(name));
        const QJSValue r = f.call(args);
        if (r.isError())
            qWarning() << name << r.toString();
        return r;
    }

    QJSValue task(bool launcher, bool startup, bool active, bool minimized, int children)
    {
        QJSValue t = m_js.newObject();
        t.setProperty(u"isLauncher"_s, launcher);
        t.setProperty(u"isStartup"_s, startup);
        t.setProperty(u"isActive"_s, active);
        t.setProperty(u"isMinimized"_s, minimized);
        t.setProperty(u"childCount"_s, children);
        return t;
    }

    QJSValue list(const QStringList &items)
    {
        QJSValue a = m_js.newArray(items.size());
        for (int i = 0; i < items.size(); ++i)
            a.setProperty(i, items.at(i));
        return a;
    }

    QStringList strings(const QJSValue &array)
    {
        QStringList out;
        const int n = array.property(u"length"_s).toInt();
        for (int i = 0; i < n; ++i)
            out << array.property(i).toString();
        return out;
    }

    struct View {
        std::unique_ptr<QQmlEngine> engine;
        std::unique_ptr<QObject> fixture;
        QQuickWindow *window = nullptr;
        QQuickItem *bar = nullptr;
    };

    // fixture.qml: a window holding a TaskBar on a stand-in model
    std::unique_ptr<View> view(const QVariantMap &settings, const QVariantList &tasks, int width = 1000,
                               const QString &edge = u"bottom"_s, int height = 48)
    {
        auto v = std::make_unique<View>();
        v->engine = std::make_unique<QQmlEngine>();
        v->engine->addImportPath(QStringLiteral(RAYE_THEME_QML_DIR));
        v->engine->addImportPath(QStringLiteral(RAYE_SHELL_QML_DIR));
        KLocalization::setupLocalizedContext(v->engine.get());
        QQmlComponent c(v->engine.get(), QUrl::fromLocalFile(QStringLiteral(RAYE_TASKBAR_TESTS "/fixture.qml")));
        QObject *o = c.beginCreate(v->engine->rootContext());
        if (!o) {
            qWarning() << c.errors();
            return nullptr;
        }
        o->setProperty("uiDir", QUrl::fromLocalFile(QStringLiteral(RAYE_TASKBAR_DIR "/contents/ui/")));
        o->setProperty("barWidth", width);
        o->setProperty("barHeight", height);
        o->setProperty("edge", edge);
        c.completeCreate();
        v->fixture.reset(o);
        for (auto it = settings.cbegin(); it != settings.cend(); ++it)
            QMetaObject::invokeMethod(o, "setOption", Q_ARG(QVariant, it.key()), Q_ARG(QVariant, it.value()));
        for (const QVariant &t : tasks)
            QMetaObject::invokeMethod(o, "add", Q_ARG(QVariant, t));
        v->window = qobject_cast<QQuickWindow *>(o);
        v->bar = o->property("bar").value<QQuickItem *>();
        if (!v->window || !v->bar)
            return nullptr;
        v->window->show();
        if (!QTest::qWaitForWindowExposed(v->window))
            return nullptr;
        QTest::qWait(50);
        return v;
    }

    static QVariantMap app(const QString &name, const QString &icon, const QVariantMap &extra = {})
    {
        QVariantMap m{{u"display"_s, name}, {u"AppName"_s, name}, {u"decoration"_s, icon},
                      {u"LauncherUrlWithoutIcon"_s, QString(u"applications:"_s + icon + u".desktop"_s)},
                      {u"AppId"_s, icon}, {u"IsLauncher"_s, false}, {u"IsStartup"_s, false},
                      {u"IsActive"_s, false}, {u"IsMinimized"_s, false}, {u"IsDemandingAttention"_s, false},
                      {u"ChildCount"_s, 0}, {u"IsWindow"_s, true}};
        for (auto it = extra.cbegin(); it != extra.cend(); ++it)
            m.insert(it.key(), it.value());
        return m;
    }

    QQuickItem *button(View *v, int index)
    {
        QVariant r;
        QMetaObject::invokeMethod(v->fixture.get(), "button", Q_RETURN_ARG(QVariant, r), Q_ARG(QVariant, index));
        return r.value<QQuickItem *>();
    }

    static QQuickItem *itemWith(QQuickItem *root, const char *property, const QString &value)
    {
        if (root->property(property).toString() == value)
            return root;
        const auto children = root->childItems();
        for (QQuickItem *c : children) {
            if (QQuickItem *found = itemWith(c, property, value))
                return found;
        }
        return nullptr;
    }

    // an item of the menu or the preview, which are windows of their own
    static QQuickItem *popupItem(View *v, const char *property, const QString &value)
    {
        const auto windows = QGuiApplication::allWindows();
        for (QWindow *w : windows) {
            auto *q = qobject_cast<QQuickWindow *>(w);
            if (!q || q == v->window || !q->isVisible())
                continue;
            if (QQuickItem *found = itemWith(q->contentItem(), property, value))
                return found;
        }
        return nullptr;
    }

    // the window of the "..." flyout, if it shows: the one with the button of
    // the last of 20 apps. A preview or a tooltip can be open beside it.
    static QQuickWindow *flyoutOf(View *v)
    {
        QQuickItem *last = popupItem(v, "title", u"App 19"_s);
        return last ? last->window() : nullptr;
    }

    static void closeApp(View *v, int index)
    {
        QMetaObject::invokeMethod(v->fixture.get(), "remove", Q_ARG(QVariant, index));
    }

    QStringList calls(View *v)
    {
        return v->fixture->property("calls").toStringList();
    }

private Q_SLOTS:
    void initTestCase()
    {
        s_self = this;
        // "End task" is in the menu only when it is allowed
        const QString config = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
        QVERIFY(QDir().mkpath(config));
        QFile rc(config + u"/rayeshellrc"_s);
        QVERIFY(rc.open(QIODevice::WriteOnly));
        rc.write("[Taskbar]\nEndTask=true\n");
        rc.close();
        QFile f(QStringLiteral(RAYE_TASKBAR_DIR "/contents/ui/taskbarlogic.js"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QString code = QString::fromUtf8(f.readAll()).remove(u".pragma library"_s);
        const QJSValue r = m_js.evaluate(code);
        QVERIFY2(!r.isError(), qPrintable(r.toString()));
        qInstallMessageHandler(collect);
    }

    void cleanupTestCase()
    {
        qInstallMessageHandler(nullptr);
    }

    void init()
    {
        m_warnings.clear();
    }

    void cleanup()
    {
        QVERIFY2(m_warnings.isEmpty(), qPrintable(m_warnings.join(u'\n')));
    }

    // Two mistakes that pass in a test window and leave the applet blank in
    // a real panel: "controller: controller" (inside the child that name is
    // its own property, so it binds to itself and stays undefined) and a
    // main.qml without a fullRepresentation (Plasma then never builds the
    // compact one either).
    void plasmaRules()
    {
        static const QRegularExpression selfBinding(u"^\\s*(\\w+)\\s*:\\s*\\1\\s*$"_s);
        QDirIterator it(QStringLiteral(RAYE_TASKBAR_DIR "/contents/ui"), {u"*.qml"_s}, QDir::Files, QDirIterator::Subdirectories);
        int files = 0;
        while (it.hasNext()) {
            QFile f(it.next());
            QVERIFY(f.open(QIODevice::ReadOnly));
            ++files;
            int line = 0;
            const QStringList lines = QString::fromUtf8(f.readAll()).split(u'\n');
            for (const QString &l : lines) {
                ++line;
                QVERIFY2(!selfBinding.match(l).hasMatch(),
                         qPrintable(u"%1:%2 binds a property to itself: %3"_s.arg(f.fileName()).arg(line).arg(l.trimmed())));
            }
        }
        QVERIFY(files > 0);
        QFile main(QStringLiteral(RAYE_TASKBAR_DIR "/contents/ui/main.qml"));
        QVERIFY(main.open(QIODevice::ReadOnly));
        const QString code = QString::fromUtf8(main.readAll());
        QVERIFY2(code.contains(u"fullRepresentation:"_s), "main.qml needs a fullRepresentation");
    }

    // A minimized window keeps its button. On Wayland the tasks model answers
    // IsHidden with IsMinimized (libtaskmanager/waylandtasksmodel.cpp), so
    // filterHidden drops every minimized window from the row: its indicator
    // and preview go, the pin comes back as a launcher, and a click on it
    // starts a second copy of the app while the first keeps running unseen.
    void minimizedWindowsKeepTheirButton()
    {
        QFile main(QStringLiteral(RAYE_TASKBAR_DIR "/contents/ui/main.qml"));
        QVERIFY(main.open(QIODevice::ReadOnly));
        const QString code = QString::fromUtf8(main.readAll());
        const qsizetype start = code.indexOf(u"TaskManager.TasksModel {"_s);
        QVERIFY2(start >= 0, "main.qml has no TasksModel, this test needs a new look");
        const QString model = code.mid(start);
        static const QRegularExpression filter(u"^\\s*(filterHidden|filterNotMinimized)\\s*:\\s*(\\S+)"_s,
                                               QRegularExpression::MultilineOption);
        auto it = filter.globalMatch(model);
        while (it.hasNext()) {
            const auto m = it.next();
            QVERIFY2(m.captured(2) == u"false"_s,
                     qPrintable(u"%1 takes minimized windows off the taskbar"_s.arg(m.captured(1))));
        }
    }

    // --- taskbarlogic.js --------------------------------------------------

    void desktopIds()
    {
        QCOMPARE(call("launcherForDesktopId", {u"org.kde.dolphin.desktop"_s}).toString(), u"applications:org.kde.dolphin.desktop"_s);
        QCOMPARE(call("launcherForDesktopId", {u"../x.desktop"_s}).toString(), QString());
        QCOMPARE(call("launcherForDesktopId", {u"/usr/share/applications/x.desktop"_s}).toString(), QString());
        QCOMPARE(call("launcherForDesktopId", {u"firefox"_s}).toString(), QString());

        QCOMPARE(call("desktopIdForLauncher", {u"applications:firefox.desktop"_s}).toString(), u"firefox.desktop"_s);
        QCOMPARE(call("desktopIdForLauncher", {u"file:///usr/share/applications/org.kde.kate.desktop"_s}).toString(), u"org.kde.kate.desktop"_s);
        QCOMPARE(call("desktopIdForLauncher", {u"applications:org.kde.dolphin.desktop?iconData=xyz"_s}).toString(), u"org.kde.dolphin.desktop"_s);
        QCOMPARE(call("desktopIdForLauncher", {u"https://example.org/a.desktop"_s}).toString(), QString());
        QCOMPARE(call("desktopIdForLauncher", {u"file:///usr/bin/xterm"_s}).toString(), QString());
        QCOMPARE(call("desktopIdForLauncher", {QString()}).toString(), QString());
    }

    void pinnedRoundTrip()
    {
        const QStringList ids{u"org.kde.dolphin.desktop"_s, u"firefox.desktop"_s, u"bad id"_s, u"firefox.desktop"_s};
        const QStringList urls = strings(call("launchersForPinned", {list(ids)}));
        QCOMPARE(urls, (QStringList{u"applications:org.kde.dolphin.desktop"_s, u"applications:firefox.desktop"_s}));
        QCOMPARE(strings(call("pinnedForLaunchers", {list(urls + QStringList{u"file:///usr/bin/foo"_s})})),
                 (QStringList{u"org.kde.dolphin.desktop"_s, u"firefox.desktop"_s}));
        QVERIFY(call("sameList", {list({u"a"_s, u"b"_s}), list({u"a"_s, u"b"_s})}).toBool());
        QVERIFY(!call("sameList", {list({u"a"_s, u"b"_s}), list({u"b"_s, u"a"_s})}).toBool());
    }

    // A pin whose app is not installed has no icon and no name: it is not
    // shown, but stays saved, in its place, for when the app is back.
    void pinsOfMissingApps()
    {
        const QStringList saved{u"gone1.desktop"_s, u"a.desktop"_s, u"gone2.desktop"_s, u"b.desktop"_s, u"c.desktop"_s};
        const QJSValue installed = m_js.evaluate(u"(function (id) { return id.indexOf('gone') !== 0 })"_s);
        const QStringList missing{u"gone1.desktop"_s, u"gone2.desktop"_s};
        QCOMPARE(strings(call("missingPins", {list(saved), installed, list({})})), missing);
        // pinned from a file that is not among the apps: it has an icon
        QCOMPARE(strings(call("missingPins", {list(saved), installed, list({u"file:///opt/x/gone1.desktop"_s, u"applications:gone2.desktop"_s})})),
                 QStringList{u"gone2.desktop"_s});
        // what the row left out stays, installed again or not
        const auto merged = [&](const QStringList &shown) {
            return strings(call("pinsAfter", {list(shown), list(saved), list(missing)}));
        };
        // nothing was changed: nothing is written
        QCOMPARE(merged({u"a.desktop"_s, u"b.desktop"_s, u"c.desktop"_s}), saved);
        // the order of the row's launchers is not the order of the pins
        QCOMPARE(merged({u"c.desktop"_s, u"b.desktop"_s, u"a.desktop"_s}), saved);
        // b unpinned, d pinned
        QCOMPARE(merged({u"c.desktop"_s, u"a.desktop"_s, u"d.desktop"_s}),
                 (QStringList{u"gone1.desktop"_s, u"a.desktop"_s, u"gone2.desktop"_s, u"c.desktop"_s, u"d.desktop"_s}));
        // the last shown one unpinned
        QCOMPARE(merged({}), (QStringList{u"gone1.desktop"_s, u"gone2.desktop"_s}));
    }

    // Plasma's tasks model shows an app twice or drops one when a bar asks
    // it to line up with another: the order is TaskbarModel's alone.
    void theTasksModelIsNeverReordered()
    {
        QFile f(QStringLiteral(RAYE_TASKBAR_DIR "/contents/ui/main.qml"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QString code = QString::fromUtf8(f.readAll());
        QVERIFY(!code.contains(u"tasksModel.move"_s));
        QVERIFY(!code.contains(u"syncLaunchers"_s));
        QCOMPARE(code.count(u"launcherList = "_s), 1);
        QVERIFY(code.contains(u"model: taskOrder"_s));
    }

    void webAppPinKeepsItsOwnEntry()
    {
        // a site a browser installed as an app: its entry, never the browser's
        const QStringList ids{u"brave-abcdefghijklmnopabcdefghijklmnop-Default.desktop"_s,
                              u"com.brave.Browser.flextop.chrome-abcdefghijklmnopabcdefghijklmnop-Profile_1.desktop"_s};
        const QStringList urls = strings(call("launchersForPinned", {list(ids)}));
        QCOMPARE(urls.size(), 2);
        QCOMPARE(strings(call("pinnedForLaunchers", {list(urls)})), ids);
        QCOMPARE(call("desktopIdForLauncher", {u"file:///home/u/.local/share/applications/brave-abcdefghijklmnopabcdefghijklmnop-Default.desktop"_s}).toString(),
                 ids.first());
    }

    void pinsOnSeveralScreens()
    {
        // "Show my taskbar apps on": pins on every taskbar only for "all"
        QVERIFY(call("showPins", {u"all"_s, true}).toBool());
        QVERIFY(call("showPins", {u"all"_s, false}).toBool());
        QVERIFY(call("showPins", {u"main-and-open"_s, true}).toBool());
        QVERIFY(!call("showPins", {u"main-and-open"_s, false}).toBool());
        QVERIFY(call("showPins", {u"open"_s, true}).toBool());
        QVERIFY(!call("showPins", {u"open"_s, false}).toBool());
    }

    void stockPinsMoveOver()
    {
        // the owner's taskbar of today: stock launchers, in order
        const QString stock = u"applications:org.kde.dolphin.desktop,applications:firefox.desktop,"
                              "applications:dev.vencord.Vesktop.desktop,applications:org.example.Notes.desktop,"
                              "applications:org.raye.store.desktop,applications:org.raye.settings.desktop"_s;
        QCOMPARE(strings(call("pinnedFromStockLaunchers", {stock, u"firefox.desktop"_s})),
                 (QStringList{u"org.kde.dolphin.desktop"_s, u"firefox.desktop"_s, u"dev.vencord.Vesktop.desktop"_s,
                              u"org.example.Notes.desktop"_s, u"org.raye.store.desktop"_s, u"org.raye.settings.desktop"_s}));
        // "default browser" becomes the browser itself, once
        QCOMPARE(strings(call("pinnedFromStockLaunchers", {u"preferred://browser,applications:firefox.desktop"_s, u"firefox.desktop"_s})),
                 (QStringList{u"firefox.desktop"_s}));
        // unknown browser: dropped, never a broken pin
        QCOMPARE(strings(call("pinnedFromStockLaunchers", {u"preferred://browser,file:///usr/share/applications/org.kde.kate.desktop"_s, QString()})),
                 (QStringList{u"org.kde.kate.desktop"_s}));
        QCOMPARE(strings(call("pinnedFromStockLaunchers", {list({u"applications:a.desktop"_s, u"https://x"_s}), QString()})),
                 (QStringList{u"a.desktop"_s}));
        QVERIFY(strings(call("pinnedFromStockLaunchers", {QString(), QString()})).isEmpty());
    }

    void jumpListRows()
    {
        const auto kinds = [this](int recent, int actions, bool valid, bool pinned, bool launcher, int children, bool endTask) {
            QJSValue info = m_js.newObject();
            info.setProperty(u"recent"_s, recent);
            info.setProperty(u"actions"_s, actions);
            info.setProperty(u"valid"_s, valid);
            info.setProperty(u"pinned"_s, pinned);
            info.setProperty(u"isLauncher"_s, launcher);
            info.setProperty(u"childCount"_s, children);
            info.setProperty(u"endTask"_s, endTask);
            const QJSValue rows = call("jumpListEntries", {info});
            QStringList out;
            for (int i = 0; i < rows.property(u"length"_s).toInt(); ++i)
                out << rows.property(i).property(u"kind"_s).toString();
            return out;
        };
        // a running pinned app with recent files and tasks
        QCOMPARE(kinds(2, 1, true, true, false, 1, false),
                 (QStringList{u"header"_s, u"recent"_s, u"recent"_s, u"header"_s, u"action"_s, u"separator"_s,
                              u"app"_s, u"unpin"_s, u"close"_s}));
        // a pin that is not running: no close
        QCOMPARE(kinds(0, 0, true, true, true, 0, true), (QStringList{u"app"_s, u"unpin"_s}));
        // a running app not pinned, End task allowed
        QCOMPARE(kinds(0, 0, true, false, false, 2, true), (QStringList{u"app"_s, u"pin"_s, u"endTask"_s, u"close"_s}));
        // a window without an app entry: nothing to pin
        QCOMPARE(kinds(0, 0, false, false, false, 1, false), (QStringList{u"close"_s}));
    }

    void fitIcons()
    {
        // 10 icons in 1000 px: all fit, 44 px each
        QJSValue r = call("fit", {u"always"_s, u"never"_s, 10, 14, 1000});
        QCOMPARE(r.property(u"labels"_s).toBool(), false);
        QCOMPARE(r.property(u"small"_s).toBool(), false);
        QCOMPARE(r.property(u"count"_s).toInt(), 10);
        QCOMPARE(r.property(u"pitch"_s).toInt(), 44);
        QCOMPARE(r.property(u"buttonWidth"_s).toInt(), 40);
        QCOMPARE(r.property(u"visible"_s).toInt(), 10);
        QCOMPARE(r.property(u"overflow"_s).toBool(), false);
        QCOMPARE(r.property(u"width"_s).toInt(), 440);
    }

    void fitOverflow()
    {
        // 30 icons in 600 px: 13 fit before the "..." (13 * 44 + 44 = 616 > 600 -> 12)
        QJSValue r = call("fit", {u"always"_s, u"never"_s, 30, 30, 600});
        QCOMPARE(r.property(u"overflow"_s).toBool(), true);
        QCOMPARE(r.property(u"visible"_s).toInt(), 12);
        QVERIFY(r.property(u"width"_s).toInt() <= 600);
    }

    // Start centres the group with the width the taskbar gives, and the
    // taskbar gets what is left: no app may be hidden by the free room on
    // the left (at 125 % one app was shown of five, at 150 % none)
    void centringHidesNoApp_data()
    {
        QTest::addColumn<int>("screen");
        QTest::addColumn<int>("apps");
        QTest::addColumn<int>("shown");
        QTest::newRow("100 %") << 1280 << 8 << 8;
        QTest::newRow("125 %") << 1024 << 5 << 5;
        QTest::newRow("125 %, many") << 1024 << 8 << 8;
        QTest::newRow("150 %") << 853 << 5 << 5;
        QTest::newRow("150 %, many") << 853 << 8 << 4;
    }

    void centringHidesNoApp()
    {
        QFETCH(int, screen);
        QFETCH(int, apps);
        QFETCH(int, shown);
        QFile f(QStringLiteral(RAYE_TASKBAR_DIR "/../org.raye.start/contents/ui/startlogic.js"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        QJSEngine start;
        QVERIFY(!start.evaluate(QString::fromUtf8(f.readAll()).remove(u".pragma library"_s)).isError());
        const QJSValue leadingSpace = start.globalObject().property(u"leadingSpace"_s);
        const int row = 324, clock = 300, gap = 4;
        const int room = screen - clock - row - gap;
        int leading = 0, visible = -1;
        for (int i = 0; i < 20; ++i) {
            const int available = room - leading;
            visible = call("fit", {u"always"_s, u"never"_s, apps, apps, available, false}).property(u"visible"_s).toInt();
            const QJSValue wanted = call("wantedWidth", {u"always"_s, u"never"_s, apps, apps, available, room, false});
            leading = leadingSpace.call({u"center"_s, screen, 0, row, wanted, room - wanted.toInt()}).toInt();
        }
        QCOMPARE(visible, shown);
    }

    void wantedWidthIsNotTheShownOne()
    {
        auto v = view({}, {app(u"A"_s, u"a"_s), app(u"B"_s, u"b"_s), app(u"C"_s, u"c"_s)}, 100);
        QVERIFY(v);
        QCOMPARE(v->bar->property("visibleCount").toInt(), 1);
        QCOMPARE(v->bar->property("wantedWidth").toInt(), 44 + 44);
        v->bar->setProperty("fullRoom", 400);
        QCOMPARE(v->bar->property("wantedWidth").toInt(), 3 * 44);
        QCOMPARE(v->bar->property("visibleCount").toInt(), 1);
    }

    void fitSmall()
    {
        QJSValue always = call("fit", {u"always"_s, u"always"_s, 3, 3, 1000});
        QCOMPARE(always.property(u"small"_s).toBool(), true);
        QCOMPARE(always.property(u"pitch"_s).toInt(), 36);
        QCOMPARE(always.property(u"buttonWidth"_s).toInt(), 32);
        // "when full": normal while 20 x 44 fits, small past it
        QCOMPARE(call("fit", {u"always"_s, u"full"_s, 20, 20, 900}).property(u"small"_s).toBool(), false);
        QJSValue full = call("fit", {u"always"_s, u"full"_s, 22, 22, 900});
        QCOMPARE(full.property(u"small"_s).toBool(), true);
        QCOMPARE(full.property(u"overflow"_s).toBool(), false);
    }

    void fitLabels()
    {
        // never combine: one labelled button per window, as wide as the room allows
        QJSValue never = call("fit", {u"never"_s, u"never"_s, 3, 5, 2000});
        QCOMPARE(never.property(u"labels"_s).toBool(), true);
        QCOMPARE(never.property(u"count"_s).toInt(), 5);
        QCOMPARE(never.property(u"buttonWidth"_s).toInt(), 200);
        QCOMPARE(never.property(u"pitch"_s).toInt(), 204);
        // narrower room: down to 160, then the "..."
        QCOMPARE(call("fit", {u"never"_s, u"never"_s, 3, 5, 900}).property(u"buttonWidth"_s).toInt(), 176);
        QJSValue tight = call("fit", {u"never"_s, u"never"_s, 3, 5, 700});
        QCOMPARE(tight.property(u"buttonWidth"_s).toInt(), 160);
        QCOMPARE(tight.property(u"overflow"_s).toBool(), true);
        QCOMPARE(tight.property(u"visible"_s).toInt(), 4);
        // combine when full: labels while they fit, icons after
        QCOMPARE(call("fit", {u"full"_s, u"never"_s, 3, 5, 900}).property(u"labels"_s).toBool(), true);
        QJSValue combined = call("fit", {u"full"_s, u"never"_s, 3, 5, 700});
        QCOMPARE(combined.property(u"labels"_s).toBool(), false);
        QCOMPARE(combined.property(u"count"_s).toInt(), 3);
        // small buttons never apply to labelled buttons
        QCOMPARE(call("fit", {u"never"_s, u"full"_s, 3, 5, 700}).property(u"small"_s).toBool(), false);
    }

    void fitEmpty()
    {
        QJSValue r = call("fit", {u"always"_s, u"never"_s, 0, 0, 0});
        QCOMPARE(r.property(u"visible"_s).toInt(), 0);
        QCOMPARE(r.property(u"overflow"_s).toBool(), false);
        QCOMPARE(r.property(u"width"_s).toInt(), 0);
        QJSValue none = call("fit", {u"always"_s, u"never"_s, 5, 5, 20});
        QCOMPARE(none.property(u"visible"_s).toInt(), 0);
        QCOMPARE(none.property(u"overflow"_s).toBool(), true);
    }

    void rowStart()
    {
        QCOMPARE(call("rowStart", {u"center"_s, 400, 1000}).toInt(), 300);
        QCOMPARE(call("rowStart", {u"center"_s, 1200, 1000}).toInt(), 0);
        QCOMPARE(call("rowStart", {u"left"_s, 400, 1000}).toInt(), 0);
    }

    void clicks()
    {
        auto act = [&](QJSValue t, const QString &button, bool shift = false, bool ctrl = false) {
            return call("clickAction", {t, button, shift, ctrl}).toString();
        };
        const QJSValue pinned = task(true, false, false, false, 0);
        const QJSValue one = task(false, false, false, false, 0);
        const QJSValue focused = task(false, false, true, false, 0);
        const QJSValue focusedMin = task(false, false, true, true, 0);
        const QJSValue group = task(false, false, true, false, 3);
        const QJSValue starting = task(false, true, false, false, 0);
        QCOMPARE(act(pinned, u"left"_s), u"launch"_s);
        QCOMPARE(act(one, u"left"_s), u"activate"_s);
        QCOMPARE(act(focused, u"left"_s), u"minimize"_s);
        QCOMPARE(act(focusedMin, u"left"_s), u"activate"_s);
        QCOMPARE(act(group, u"left"_s), u"cycle"_s);
        QCOMPARE(act(starting, u"left"_s), u"none"_s);
        QCOMPARE(act(one, u"middle"_s), u"newInstance"_s);
        QCOMPARE(act(pinned, u"middle"_s), u"launch"_s);
        QCOMPARE(act(focused, u"left"_s, true), u"newInstance"_s);
        QCOMPARE(act(focused, u"left"_s, true, true), u"newInstance"_s);
        QCOMPARE(act(one, u"right"_s), u"none"_s);

        QCOMPARE(call("nextInGroup", {3, -1}).toInt(), 0);
        QCOMPARE(call("nextInGroup", {3, 0}).toInt(), 1);
        QCOMPARE(call("nextInGroup", {3, 2}).toInt(), 0);
        QCOMPARE(call("nextInGroup", {0, -1}).toInt(), -1);
    }

    void indicators()
    {
        QCOMPARE(call("indicator", {task(true, false, false, false, 0)}).toString(), u"none"_s);
        // an app starting: the loading pill until its window shows
        QCOMPARE(call("indicator", {task(false, true, false, false, 0)}).toString(), u"starting"_s);
        QCOMPARE(call("indicator", {task(true, true, false, false, 0)}).toString(), u"starting"_s);
        QCOMPARE(call("indicator", {task(false, false, false, false, 0)}).toString(), u"running"_s);
        QCOMPARE(call("indicator", {task(false, false, true, false, 0)}).toString(), u"focused"_s);
        QCOMPARE(call("indicator", {task(false, false, true, true, 0)}).toString(), u"running"_s);
    }

    void badges()
    {
        QCOMPARE(call("badgeText", {0}).toString(), QString());
        QCOMPARE(call("badgeText", {-3}).toString(), QString());
        QCOMPARE(call("badgeText", {1}).toString(), u"1"_s);
        QCOMPARE(call("badgeText", {99}).toString(), u"99"_s);
        QCOMPARE(call("badgeText", {100}).toString(), u"99+"_s);
        QCOMPARE(call("badgeText", {QJSValue()}).toString(), QString());
        QCOMPARE(call("appKey", {u"applications:org.kde.Dolphin.desktop"_s, u"x"_s}).toString(), u"org.kde.dolphin"_s);
        QCOMPARE(call("appKey", {QString(), u"firefox"_s}).toString(), u"firefox"_s);
        QCOMPARE(call("appKey", {QString(), u"org.kde.kate.desktop"_s}).toString(), u"org.kde.kate"_s);
    }

    void numbers()
    {
        QCOMPARE(call("indexForNumber", {1, 5}).toInt(), 0);
        QCOMPARE(call("indexForNumber", {5, 5}).toInt(), 4);
        QCOMPARE(call("indexForNumber", {6, 5}).toInt(), -1);
        QCOMPARE(call("indexForNumber", {0, 5}).toInt(), -1);
    }

    // A pointer sweeping right then back over five 40 px buttons 44 px
    // apart, dragging the first one: each button is passed once, at its
    // middle, and a hand that shakes on the line never swaps back and forth.
    // A dragged button never leaves the row: not over the Start button on
    // the left, not past the last button on the right (five buttons, 44 px).
    void dragStaysInTheRow()
    {
        QCOMPARE(call("clampedShift", {0, -300, 44, 5}).toNumber(), 0.0);
        QCOMPARE(call("clampedShift", {2, -300, 44, 5}).toNumber(), -88.0);
        QCOMPARE(call("clampedShift", {2, 500, 44, 5}).toNumber(), 88.0);
        QCOMPARE(call("clampedShift", {4, 100, 44, 5}).toNumber(), 0.0);
        QCOMPARE(call("clampedShift", {1, 30, 44, 5}).toNumber(), 30.0);
        // a single button cannot move at all
        QCOMPARE(call("clampedShift", {0, 50, 44, 1}).toNumber(), 0.0);
    }

    void trayStandsAfterTheApps()
    {
        const auto after = [&](const QStringList &order) { return call("trayAfterApps", {m_js.toScriptValue(order)}).toBool(); };
        QVERIFY(after({u"start"_s, u"apps"_s, u"tray"_s, u"quick"_s, u"clock"_s}));
        QVERIFY(!after({u"start"_s, u"tray"_s, u"quick"_s, u"clock"_s, u"apps"_s}));
        QVERIFY(!after({u"apps"_s, u"tray"_s, u"start"_s}));
    }

    // Names beside the icons: a pinned app with no window keeps to its icon,
    // and the room it leaves goes to the windows
    void closedAppsKeepToTheirIcon()
    {
        const QJSValue row = m_js.toScriptValue(QVariantList{true, false, true, false});
        const auto fit = [&](int room) {
            return call("fit", {u"never"_s, u"never"_s, 4, 4, room, false, false, row}).toVariant().toMap();
        };
        const QVariantMap wide = fit(1000);
        QCOMPARE(wide.value(u"steps"_s).toList(), (QVariantList{44, 204, 44, 204}));
        QCOMPARE(wide.value(u"width"_s).toInt(), 496);
        QCOMPARE(wide.value(u"visible"_s).toInt(), 4);
        // 88 px of icons and two names of 160 + 4 px just fit
        QCOMPARE(fit(416).value(u"overflow"_s).toBool(), false);
        const QVariantMap tight = fit(415);
        QCOMPARE(tight.value(u"overflow"_s).toBool(), true);
        QCOMPARE(tight.value(u"visible"_s).toInt(), 3);
        QVERIFY(tight.value(u"width"_s).toInt() <= 415);
        // icons alone, or no closed app: one width for all, as before
        QVERIFY(call("fit", {u"always"_s, u"never"_s, 4, 4, 1000, false, false, row}).property(u"steps"_s).isNull());
        QVERIFY(call("fit", {u"never"_s, u"never"_s, 4, 4, 1000, false, false, m_js.toScriptValue(QVariantList{false, false})}).property(u"steps"_s).isNull());
        // held and dropped over the wide ones: passed at their middles, never past the row
        const QJSValue steps = m_js.toScriptValue(wide.value(u"steps"_s).toList());
        QCOMPARE(call("clampedShift", {0, 900, 204, 4, steps}).toNumber(), 452.0);
        QCOMPARE(call("clampedShift", {2, -900, 204, 4, steps}).toNumber(), -248.0);
        QCOMPARE(call("dragSlot", {0, -1, 145, 204, 200, 4, steps}).toInt(), 0);
        QCOMPARE(call("dragSlot", {0, -1, 147, 204, 200, 4, steps}).toInt(), 1);
        QCOMPARE(call("dragSlot", {0, 1, 110, 204, 200, 4, steps}).toInt(), 1);
        QCOMPARE(call("dragSlot", {0, 1, 100, 204, 200, 4, steps}).toInt(), 0);
    }

    void dragSlots()
    {
        QList<int> seen;
        int t = -1;
        auto step = [&](qreal px) {
            t = call("dragSlot", {0, t, px, 44, 40, 5}).toInt();
            if (seen.isEmpty() || seen.last() != t)
                seen << t;
        };
        for (qreal px = 20; px <= 210; px += 1)
            step(px);
        QCOMPARE(seen, (QList<int>{0, 1, 2, 3, 4}));
        // past the middle of the third button (2 * 44 + 20), not its edge
        t = -1;
        QCOMPARE(call("dragSlot", {0, -1, 108, 44, 40, 5}).toInt(), 1);
        QCOMPARE(call("dragSlot", {0, -1, 109, 44, 40, 5}).toInt(), 2);
        // shaking around a middle: one step, and no step back
        t = 1;
        seen = {1};
        for (int i = 0; i < 20; ++i)
            step(i % 2 ? 106 : 110);
        QCOMPARE(seen, (QList<int>{1, 2}));
        // back left: the button that moved over is passed at its middle
        for (qreal px = 110; px >= 0; px -= 1)
            step(px);
        QCOMPARE(seen, (QList<int>{1, 2, 1, 0}));
        QCOMPARE(call("shiftedSlot", {1, 0, 2}).toInt(), 0);
        QCOMPARE(call("shiftedSlot", {2, 0, 2}).toInt(), 1);
        QCOMPARE(call("shiftedSlot", {3, 0, 2}).toInt(), 3);
        QCOMPARE(call("shiftedSlot", {0, 0, 2}).toInt(), 0);
        QCOMPARE(call("shiftedSlot", {1, 3, 1}).toInt(), 2);
        QCOMPARE(call("shiftedSlot", {1, -1, -1}).toInt(), 1);
    }

    // --- TaskBar.qml on a stand-in model ----------------------------------

    void rowAndIndicators()
    {
        auto v = view({}, {app(u"Files"_s, u"org.kde.dolphin"_s, {{u"IsLauncher"_s, true}, {u"IsWindow"_s, false}}),
                           app(u"Firefox"_s, u"firefox"_s, {{u"IsActive"_s, true}}),
                           app(u"Kate"_s, u"org.kde.kate"_s)});
        QVERIFY(v);
        QCOMPARE(v->bar->property("buttonCount").toInt(), 3);
        QCOMPARE(button(v.get(), 0)->property("indicator").toString(), u"none"_s);
        QCOMPARE(button(v.get(), 1)->property("indicator").toString(), u"focused"_s);
        QCOMPARE(button(v.get(), 2)->property("indicator").toString(), u"running"_s);
        // the long pill once its 167 ms are over
        QTRY_COMPARE(button(v.get(), 1)->findChild<QQuickItem *>(u"pill"_s)->width(), 16.0);
        QTRY_COMPARE(button(v.get(), 2)->findChild<QQuickItem *>(u"pill"_s)->width(), 6.0);
        QCOMPARE(button(v.get(), 0)->findChild<QQuickItem *>(u"pill"_s)->opacity(), 0.0);
        // centred in the bar when no Start button is next to it
        QCOMPARE(v->bar->property("rowX").toInt(), (1000 - 3 * 44) / 2);
        QCOMPARE(button(v.get(), 1)->width(), 40.0);
    }

    // Windows 10: square buttons as tall as the taskbar, side by side, and a
    // line along the bottom of a running app
    void windows10Buttons()
    {
        auto v = view({{u"windows10"_s, true}, {u"alignment"_s, u"left"_s}},
                      {app(u"Files"_s, u"org.kde.dolphin"_s, {{u"IsLauncher"_s, true}, {u"IsWindow"_s, false}}),
                       app(u"Firefox"_s, u"firefox"_s, {{u"IsActive"_s, true}}),
                       app(u"Kate"_s, u"org.kde.kate"_s, {{u"ChildCount"_s, 2}})});
        QVERIFY(v);
        QQuickItem *active = button(v.get(), 1);
        QCOMPARE(active->width(), 48.0);
        QCOMPARE(active->height(), 48.0);
        QCOMPARE(active->findChild<QQuickItem *>(u"backplate"_s)->property("radius").toReal(), 0.0);
        QTRY_COMPARE(active->findChild<QQuickItem *>(u"pill"_s)->width(), 48.0);
        QCOMPARE(active->findChild<QQuickItem *>(u"pill"_s)->height(), 2.0);
        QTRY_COMPARE(button(v.get(), 2)->findChild<QQuickItem *>(u"pill"_s)->width(), 36.0);
        QCOMPARE(button(v.get(), 0)->findChild<QQuickItem *>(u"pill"_s)->opacity(), 0.0);
        // two windows of one app show a second edge, one window does not
        QVERIFY(button(v.get(), 2)->findChild<QQuickItem *>(u"groupEdge"_s)->isVisible());
        QVERIFY(!active->findChild<QQuickItem *>(u"groupEdge"_s)->isVisible());
        // the line sits on the bottom edge
        QQuickItem *line = button(v.get(), 2)->findChild<QQuickItem *>(u"pill"_s);
        QCOMPARE(line->mapToScene(QPointF(0, line->height())).y(), 48.0);
        QCOMPARE(button(v.get(), 2)->x() - button(v.get(), 1)->x(), 48.0);
    }

    // a blue key under each window in the retro look, none under a pinned app
    void retroButtons()
    {
        auto v = view({{u"retro"_s, true}, {u"alignment"_s, u"left"_s}, {u"combine"_s, u"never"_s}},
                      {app(u"Files"_s, u"org.kde.dolphin"_s, {{u"IsLauncher"_s, true}, {u"IsWindow"_s, false}}),
                       app(u"Firefox"_s, u"firefox"_s, {{u"IsActive"_s, true}})},
                      1000, u"bottom"_s, 40);
        QVERIFY(v);
        auto key = [this, &v](int i) { return button(v.get(), i)->findChild<QQuickItem *>(u"retroPlate"_s); };
        QVERIFY(key(0) && key(1));
        QVERIFY(!key(0)->property("active").toBool());
        QVERIFY(key(1)->property("active").toBool());
        QVERIFY(key(1)->property("item").value<QQuickItem *>()->property("sunken").toBool());
        QCOMPARE(button(v.get(), 1)->findChild<QQuickItem *>(u"pill"_s)->opacity(), 0.0);
        QVERIFY(button(v.get(), 1)->width() > 100);
    }

    // a dark icon gets a light plate on the blue bar, in the retro look only
    void retroLightPlate()
    {
        for (const bool retro : {true, false}) {
            auto v = view({{u"retro"_s, retro}, {u"alignment"_s, u"left"_s}},
                          {app(u"Files"_s, u"org.kde.dolphin"_s, {{u"IsLauncher"_s, true}, {u"IsWindow"_s, false}}),
                           app(u"Firefox"_s, u"firefox"_s)},
                          1000, u"bottom"_s, 40);
            QVERIFY(v);
            const auto plate = [this, &v](int i) { return button(v.get(), i)->findChild<QQuickItem *>(u"lightPlate"_s); };
            const auto give = [this, &v](int i, const QColor &color) {
                QPixmap map(32, 32);
                map.fill(color);
                button(v.get(), i)->setProperty("iconSource", QVariant::fromValue(QIcon(map)));
            };
            give(0, QColor(0x1d, 0x4f, 0xb8));
            give(1, Qt::white);
            QCOMPARE(plate(0)->property("active").toBool(), retro);
            QVERIFY(!plate(1)->property("active").toBool());
            // the icon stays in the middle of its button
            auto *icon = button(v.get(), 0)->findChild<QQuickItem *>(u"icon"_s);
            QCOMPARE(icon->x() + icon->width() / 2, button(v.get(), 0)->width() / 2);
        }
    }

    // the same plate on a bar painted in the accent (Blocks), square there
    void accentBarLightPlate()
    {
        for (const bool accentBar : {true, false}) {
            auto v = view({{u"windows10"_s, true}, {u"alignment"_s, u"left"_s}},
                          {app(u"Files"_s, u"org.kde.dolphin"_s, {{u"IsLauncher"_s, true}, {u"IsWindow"_s, false}}),
                           app(u"Firefox"_s, u"firefox"_s)},
                          1000, u"bottom"_s, 40);
            QVERIFY(v);
            const auto plate = [this, &v](int i) { return button(v.get(), i)->findChild<QQuickItem *>(u"lightPlate"_s); };
            for (int i : {0, 1})
                QVERIFY(button(v.get(), i)->setProperty("accentBar", accentBar));
            const QColor bar = button(v.get(), 0)->property("barColor").value<QColor>();
            QVERIFY(bar.isValid());
            const auto give = [this, &v](int i, const QColor &color) {
                QPixmap map(32, 32);
                map.fill(color);
                button(v.get(), i)->setProperty("iconSource", QVariant::fromValue(QIcon(map)));
            };
            give(0, bar);
            give(1, bar.lightnessF() < 0.5 ? QColor(Qt::white) : QColor(Qt::black));
            QCOMPARE(plate(0)->property("active").toBool(), accentBar);
            QVERIFY(!plate(1)->property("active").toBool());
            if (accentBar)
                QCOMPARE(plate(0)->property("item").value<QQuickItem *>()->property("radius").toReal(), 0.0);
        }
    }

    // glass plates in the Windows 7 look: none under a pinned app, brighter
    // for the window in use, the edges of the others behind a group
    void windows7Buttons()
    {
        auto v = view({{u"windows7"_s, true}, {u"alignment"_s, u"left"_s}},
                      {app(u"Files"_s, u"org.kde.dolphin"_s, {{u"IsLauncher"_s, true}, {u"IsWindow"_s, false}}),
                       app(u"Firefox"_s, u"firefox"_s, {{u"IsActive"_s, true}}),
                       app(u"Kate"_s, u"org.kde.kate"_s, {{u"ChildCount"_s, 5}})},
                      1000, u"bottom"_s, 40);
        QVERIFY(v);
        auto plate = [this, &v](int i) { return button(v.get(), i)->findChild<QQuickItem *>(u"glassPlate"_s); };
        QCOMPARE(button(v.get(), 1)->width(), 60.0);
        QCOMPARE(button(v.get(), 1)->height(), 36.0);
        QCOMPARE(button(v.get(), 2)->x() - button(v.get(), 1)->x(), 62.0);
        QVERIFY(plate(0) && plate(1) && plate(2));
        QVERIFY(!plate(0)->isVisible());
        QVERIFY(plate(2)->isVisible());
        QVERIFY(plate(1)->property("strength").toReal() > plate(2)->property("strength").toReal());
        std::function<int(QQuickItem *)> edges = [&edges](QQuickItem *item) {
            int n = item->objectName() == u"glassEdge"_s ? 1 : 0;
            const auto children = item->childItems();
            for (QQuickItem *c : children)
                n += edges(c);
            return n;
        };
        QCOMPARE(edges(button(v.get(), 1)), 0);
        QCOMPARE(edges(button(v.get(), 2)), 2);
        QCOMPARE(plate(2)->width(), 54.0);
        QCOMPARE(button(v.get(), 1)->findChild<QQuickItem *>(u"pill"_s)->opacity(), 0.0);
        // the plate lights up under the mouse, the icon keeps its colours
        // (the buttons slide to their places first)
        QTest::qWait(300);
        auto *kate = button(v.get(), 2);
        QTest::mouseMove(v->window, QPoint(2, 2));
        QTest::mouseMove(v->window, kate->mapToScene(QPointF(27, 18)).toPoint());
        QTRY_VERIFY(plate(2)->property("hovered").toBool());
        QVERIFY(!kate->findChild<QQuickItem *>(u"icon"_s)->property("active").toBool());
        // the other looks do not make the glass at all
        auto eleven = view({}, {app(u"Firefox"_s, u"firefox"_s, {{u"IsActive"_s, true}})});
        QVERIFY(eleven);
        QVERIFY(!button(eleven.get(), 0)->findChild<QQuickItem *>(u"glassPlate"_s));
    }

    // Plasma's panel follows the look, and keeps a thickness that is the user's
    void panelThicknessFollowsTheLook()
    {
        QCOMPARE(call("panelThickness", {48, 40, true}).toInt(), 40);
        QCOMPARE(call("panelThickness", {40, 48, true}).toInt(), 48);
        QCOMPARE(call("panelThickness", {40, 40, true}).toInt(), 0);
        // the session starts after the update: only 48 to 40
        QCOMPARE(call("panelThickness", {48, 40, false}).toInt(), 40);
        QCOMPARE(call("panelThickness", {40, 48, false}).toInt(), 0);
        // made by hand, or chosen in Settings
        QCOMPARE(call("panelThickness", {56, 40, true}).toInt(), 0);
        QCOMPARE(call("panelThickness", {48, 60, true}).toInt(), 0);
        // a panel at the height of Settings follows undo, reset and another look
        QCOMPARE(call("panelThickness", {60, 48, true, 60}).toInt(), 48);
        QCOMPARE(call("panelThickness", {48, 60, true, 48}).toInt(), 60);
        QCOMPARE(call("panelThickness", {56, 40, true, 60}).toInt(), 0);
    }

    // the order chosen in Settings, on a bar that also has somebody's own
    // applet, and on one without a tray (another screen's)
    void appletsTakeTheChosenOrder()
    {
        QJSValue kinds = m_js.newObject();
        const QStringList names{u"org.raye.start"_s, u"org.raye.taskbar"_s, u"org.kde.plasma.weather"_s, u"org.kde.plasma.systemtray"_s,
                                u"org.raye.quicksettings"_s, u"org.raye.clock"_s};
        for (int i = 0; i < names.size(); ++i)
            kinds.setProperty(QString::number(i + 1), names[i]);
        const QStringList now{u"1"_s, u"2"_s, u"3"_s, u"4"_s, u"5"_s, u"6"_s};
        const QStringList usual{u"start"_s, u"apps"_s, u"tray"_s, u"quick"_s, u"clock"_s};
        QCOMPARE(strings(call("appletOrder", {list(now), kinds, list(usual)})), now);
        const QStringList mine{u"clock"_s, u"start"_s, u"apps"_s, u"quick"_s, u"tray"_s};
        QCOMPARE(strings(call("appletOrder", {list(now), kinds, list(mine)})), QStringList({u"6"_s, u"1"_s, u"3"_s, u"2"_s, u"5"_s, u"4"_s}));
        QCOMPARE(strings(call("appletOrder", {list({u"1"_s, u"2"_s, u"6"_s}), kinds, list(mine)})), QStringList({u"6"_s, u"1"_s, u"2"_s}));
        QVERIFY(call("startBeside", {list(mine)}).toBool());
        QVERIFY(!call("startBeside", {list({u"apps"_s, u"start"_s})}).toBool());
    }

    // a taskbar on a side of the screen: the buttons stacked from the top,
    // icons only (no label fits across), the pill on the screen-edge side
    void stackedOnASide()
    {
        for (const QString edge : {u"left"_s, u"right"_s}) {
            auto v = view({{u"combine"_s, u"never"_s}},
                          {app(u"Files"_s, u"org.kde.dolphin"_s), app(u"Firefox"_s, u"firefox"_s, {{u"IsActive"_s, true}}),
                           app(u"Kate"_s, u"org.kde.kate"_s)},
                          48, edge, 600);
            QVERIFY(v);
            QVERIFY(!v->bar->property("labels").toBool());
            QQuickItem *first = button(v.get(), 0);
            QQuickItem *second = button(v.get(), 1);
            // (a live change of edge eases the buttons to their new places)
            QTRY_COMPARE(first->mapToScene(QPointF(0, 0)).x(), 4.0);
            QTRY_COMPARE(second->y() - first->y(), 44.0);
            QCOMPARE(second->x(), first->x());
            QCOMPARE(first->width(), 40.0);
            QCOMPARE(first->height(), 40.0);
            // the whole button stays inside the narrow bar
            const QString at = edge + u": button from "_s + QString::number(first->mapToScene(QPointF(0, 0)).x())
                + u" wide "_s + QString::number(first->width()) + u" in a window "_s + QString::number(v->window->width());
            QVERIFY2(first->mapToScene(QPointF(0, 0)).x() >= 0, qPrintable(at));
            QVERIFY2(first->mapToScene(QPointF(first->width(), 0)).x() <= 48, qPrintable(at));
            QQuickItem *pill = second->findChild<QQuickItem *>(u"pill"_s);
            QTRY_COMPARE(pill->height(), 16.0);
            QCOMPARE(pill->width(), 3.0);
            const qreal pillX = pill->mapToScene(QPointF(0, 0)).x();
            const QString where = edge + u" pill at x "_s + QString::number(pillX) + u", button at "_s
                + QString::number(second->mapToScene(QPointF(0, 0)).x());
            if (edge == u"left"_s)
                QVERIFY2(pillX < 8, qPrintable(where));
            else // as far from the right edge as the left pill from the left one
                QVERIFY2(pillX + pill->width() > 40, qPrintable(where));
        }
        // a bar at the top keeps its row, with the pill along the top
        auto top = view({}, {app(u"Firefox"_s, u"firefox"_s, {{u"IsActive"_s, true}})}, 1000, u"top"_s, 48);
        QVERIFY(top);
        QQuickItem *pill = button(top.get(), 0)->findChild<QQuickItem *>(u"pill"_s);
        QTRY_COMPARE(pill->width(), 16.0);
        QVERIFY(pill->mapToScene(QPointF(0, 0)).y() < 8);
    }

    void leftAligned()
    {
        auto v = view({{u"alignment"_s, u"left"_s}}, {app(u"Kate"_s, u"org.kde.kate"_s)});
        QVERIFY(v);
        QCOMPARE(v->bar->property("rowX").toInt(), 0);
    }

    void clicking()
    {
        auto v = view({}, {app(u"Files"_s, u"org.kde.dolphin"_s, {{u"IsLauncher"_s, true}, {u"IsWindow"_s, false}}),
                           app(u"Firefox"_s, u"firefox"_s, {{u"IsActive"_s, true}}),
                           app(u"Kate"_s, u"org.kde.kate"_s)});
        QVERIFY(v);
        QTest::mouseClick(v->window, Qt::LeftButton, {}, button(v.get(), 0)->mapToScene(QPointF(20, 20)).toPoint());
        QTest::mouseClick(v->window, Qt::LeftButton, {}, button(v.get(), 1)->mapToScene(QPointF(20, 20)).toPoint());
        QTest::mouseClick(v->window, Qt::LeftButton, {}, button(v.get(), 2)->mapToScene(QPointF(20, 20)).toPoint());
        QTest::mouseClick(v->window, Qt::MiddleButton, {}, button(v.get(), 2)->mapToScene(QPointF(20, 20)).toPoint());
        QTest::mouseClick(v->window, Qt::LeftButton, Qt::ShiftModifier, button(v.get(), 1)->mapToScene(QPointF(20, 20)).toPoint());
        QCOMPARE(calls(v.get()), (QStringList{u"launch 0"_s, u"minimize 1"_s, u"activate 2"_s, u"newInstance 2"_s, u"newInstance 1"_s}));
        // Meta+3
        QMetaObject::invokeMethod(v->bar, "activateTaskAtIndex", Q_ARG(QVariant, 2));
        QCOMPARE(calls(v.get()).last(), u"activate 2"_s);
    }

    // Fitts: a button takes the clicks down to the screen's bottom edge, up
    // to the bar's top and across half the gap to each neighbour
    void clicksReachTheEdges()
    {
        auto v = view({}, {app(u"Files"_s, u"org.kde.dolphin"_s, {{u"IsLauncher"_s, true}, {u"IsWindow"_s, false}}),
                           app(u"Firefox"_s, u"firefox"_s, {{u"IsActive"_s, true}}),
                           app(u"Kate"_s, u"org.kde.kate"_s)});
        QVERIFY(v);
        const auto at = [&](int index, qreal dx) {
            return QPoint(int(button(v.get(), index)->mapToScene(QPointF(dx, 0)).x()), 0);
        };
        // the last row of pixels of the screen, under Firefox
        QTest::mouseClick(v->window, Qt::LeftButton, {}, at(1, 20) + QPoint(0, 47));
        // the top of the bar, over Kate
        QTest::mouseClick(v->window, Qt::LeftButton, {}, at(2, 20));
        // the gap between Files and Firefox: each side goes to its own button
        QTest::mouseClick(v->window, Qt::LeftButton, {}, at(0, 41) + QPoint(0, 24));
        QTest::mouseClick(v->window, Qt::LeftButton, {}, at(1, -1) + QPoint(0, 24));
        QCOMPARE(calls(v.get()), (QStringList{u"minimize 1"_s, u"activate 2"_s, u"launch 0"_s, u"minimize 1"_s}));
        // pointing at the bottom edge lights the button
        QTest::mouseMove(v->window, at(2, 20) + QPoint(0, 47));
        QTRY_VERIFY(button(v.get(), 2)->property("hovered").toBool());
    }

    // Dragging a button: it stays under the pointer to the pixel, the others
    // slide over once each as the pointer passes their middle, and what is
    // let go is the order that was shown. Slow and fast, both ways.
    void dragToReorder_data()
    {
        QTest::addColumn<int>("from");
        QTest::addColumn<int>("travel");
        QTest::addColumn<int>("stepPx");
        QTest::addColumn<int>("to");
        QTest::newRow("pinned, slowly right") << 0 << 100 << 2 << 2;
        QTest::newRow("open, fast right") << 1 << 140 << 17 << 4;
        QTest::newRow("open, slowly left") << 3 << -100 << 3 << 1;
        QTest::newRow("pinned, fast left") << 4 << -180 << 23 << 0;
        // let go far past either end of the row
        QTest::newRow("open, far past the end") << 2 << 400 << 20 << 4;
        QTest::newRow("open, far before the start") << 2 << -400 << 20 << 0;
    }

    void dragToReorder()
    {
        QFETCH(int, from);
        QFETCH(int, travel);
        QFETCH(int, stepPx);
        QFETCH(int, to);
        auto v = view({}, {app(u"Files"_s, u"org.kde.dolphin"_s, {{u"IsLauncher"_s, true}, {u"IsWindow"_s, false}}),
                           app(u"Firefox"_s, u"firefox"_s),
                           app(u"Kate"_s, u"org.kde.kate"_s),
                           app(u"Mail"_s, u"org.kde.kmail2"_s),
                           app(u"Store"_s, u"org.raye.store"_s, {{u"IsLauncher"_s, true}, {u"IsWindow"_s, false}})});
        QVERIFY(v);
        QList<QPointer<QQuickItem>> buttons;
        for (int i = 0; i < 5; ++i)
            buttons << button(v.get(), i);
        QQuickItem *dragged = buttons.at(from);
        const qreal pitch = v->bar->property("layout").toMap().value(u"pitch"_s).toReal();
        // the row has finished sliding in
        QTRY_COMPARE(dragged->x(), from * pitch);
        QTRY_COMPARE(dragged->parentItem()->x(), v->bar->property("rowX").toReal());
        const qreal startX = dragged->x();
        const QPoint press = dragged->mapToScene(QPointF(20, 20)).toPoint();

        QTest::mouseMove(v->window, press);
        QTest::mousePress(v->window, Qt::LeftButton, {}, press);
        // each other button: the places it was shown at, in order
        QList<QList<qreal>> places(5);
        const int dir = travel > 0 ? 1 : -1;
        for (int moved = stepPx; moved <= qAbs(travel) + stepPx - 1; moved += stepPx) {
            const int d = dir * qMin(moved, qAbs(travel));
            QTest::mouseMove(v->window, press + QPoint(d, 0));
            if (qAbs(d) <= qApp->styleHints()->startDragDistance())
                continue;
            QVERIFY(dragged->property("dragging").toBool());
            // under the pointer to the pixel, but never out of the row: it
            // stops at the first and the last place (not over Start)
            const qreal shift = qBound(-from * pitch, qreal(d), (4 - from) * pitch);
            QCOMPARE(dragged->mapToItem(dragged->parentItem(), QPointF(0, 0)).x(), startX + shift);
            for (int i = 0; i < 5; ++i) {
                if (i == from)
                    continue;
                const qreal place = buttons.at(i)->property("slot").toInt() * pitch;
                if (places[i].isEmpty() || places[i].last() != place)
                    places[i] << place;
            }
        }
        // the ones passed moved over once, the others not at all
        for (int i = 0; i < 5; ++i) {
            if (i == from)
                continue;
            const bool passed = (from < to && i > from && i <= to) || (from > to && i >= to && i < from);
            QCOMPARE(places[i].size(), passed ? 2 : 1);
            if (passed)
                QCOMPARE(places[i].last() - places[i].first(), from < to ? -pitch : pitch);
        }
        QTest::mouseRelease(v->window, Qt::LeftButton, {}, press + QPoint(travel, 0));
        QCOMPARE(calls(v.get()), QStringList{QString(u"move %1 %2"_s).arg(from).arg(to)});
        // let go, it eases in from where it was shown, still in the row: it
        // used to jump out to the pointer and slide back
        const qreal landing = dragged->mapToItem(dragged->parentItem(), QPointF(0, 0)).x();
        QVERIFY2(landing >= 0 && landing <= 4 * pitch, qPrintable(QString::number(landing)));
        // nobody slides back to the old order on the way
        for (int i = 0; i < 5; ++i) {
            if (i != from)
                QCOMPARE(buttons.at(i)->x(), places[i].last());
        }
        QTRY_COMPARE(dragged->mapToItem(dragged->parentItem(), QPointF(0, 0)).x(), to * pitch);
        QCOMPARE(button(v.get(), to), dragged);
    }

    void badgeAndAttention()
    {
        auto v = view({}, {app(u"Mail"_s, u"org.kde.kmail2"_s, {{u"IsDemandingAttention"_s, true}}),
                           app(u"Chat"_s, u"org.kde.neochat"_s)});
        QVERIFY(v);
        QMetaObject::invokeMethod(v->fixture.get(), "setBadge", Q_ARG(QVariant, u"org.kde.neochat"_s), Q_ARG(QVariant, 120));
        QTRY_COMPARE(button(v.get(), 1)->property("badge").toString(), u"99+"_s);
        QCOMPARE(button(v.get(), 0)->property("badge").toString(), QString());
        QVERIFY(button(v.get(), 0)->property("attention").toBool());
        QVERIFY(!button(v.get(), 1)->property("attention").toBool());
        // badges off in Settings: none shown
        QMetaObject::invokeMethod(v->fixture.get(), "setOption", Q_ARG(QVariant, u"badges"_s), Q_ARG(QVariant, false));
        QTRY_COMPARE(button(v.get(), 1)->property("badge").toString(), QString());
        // flashing off: no amber backplate
        QMetaObject::invokeMethod(v->fixture.get(), "setOption", Q_ARG(QVariant, u"flashing"_s), Q_ARG(QVariant, false));
        QTRY_VERIFY(!button(v.get(), 0)->property("attention").toBool());
    }

    void labels()
    {
        auto v = view({{u"combine"_s, u"never"_s}}, {app(u"Files"_s, u"org.kde.dolphin"_s),
                                                    app(u"Kate"_s, u"org.kde.kate"_s)});
        QVERIFY(v);
        QVERIFY(v->bar->property("labels").toBool());
        QCOMPARE(button(v.get(), 0)->width(), 200.0);
        QVERIFY(button(v.get(), 0)->property("labelShown").toBool());
    }

    // The labels ask the model to regroup, and the layout is made from its
    // counts: asked in the middle of that, the row kept the old way until the
    // shell was started again.
    void combineFollowsAtOnce()
    {
        auto v = view({{u"combine"_s, u"always"_s}}, {app(u"Files"_s, u"org.kde.dolphin"_s),
                                                      app(u"Kate"_s, u"org.kde.kate"_s, {{u"ChildCount"_s, 3}})});
        QVERIFY(v);
        v->fixture->setProperty("regroups", true);
        const auto choose = [&](const QString &combine) {
            QMetaObject::invokeMethod(v->fixture.get(), "setOption", Q_ARG(QVariant, u"combine"_s), Q_ARG(QVariant, combine));
        };
        for (int i = 0; i < 5; ++i) {
            for (const QString &apart : {u"never"_s, u"full"_s}) {
                choose(apart);
                QTRY_COMPARE(v->bar->property("buttonCount").toInt(), 4);
                QVERIFY(v->bar->property("labels").toBool());
                choose(u"always"_s);
                QTRY_COMPARE(v->bar->property("buttonCount").toInt(), 2);
                QVERIFY(!v->bar->property("labels").toBool());
            }
        }
    }

    void overflow()
    {
        QVariantList many;
        for (int i = 0; i < 20; ++i)
            many << app(u"App %1"_s.arg(i), u"org.kde.kate"_s, {{u"AppId"_s, u"app%1"_s.arg(i)}, {u"LauncherUrlWithoutIcon"_s, QString()}});
        auto v = view({}, many, 400);
        QVERIFY(v);
        QVERIFY(v->bar->property("overflowing").toBool());
        QCOMPARE(v->bar->property("visibleCount").toInt(), 8);
        QVERIFY(button(v.get(), 7)->isVisible());
        QVERIFY(!button(v.get(), 8)->isVisible());
        QQuickItem *more = v->bar->findChild<QQuickItem *>(u"overflowButton"_s);
        QVERIFY(more && more->isVisible());
        QCOMPARE(more->property("hiddenCount").toInt(), 12);
        // the flyout is the size of what is in it, and is placed at that size
        QVERIFY(QMetaObject::invokeMethod(v->bar, "openOverflow"));
        QQuickWindow *flyout = nullptr;
        QTRY_VERIFY((flyout = flyoutOf(v.get())));
        QCOMPARE(flyout->size(), QSize(5 * 44 - 4 + 16, 3 * 44 - 4 + 16));
        QQuickItem *grid = popupItem(v.get(), "objectName", u"overflowGrid"_s);
        QVERIFY(grid);
        QTRY_COMPARE(QSizeF(grid->implicitWidth() + 16, grid->implicitHeight() + 16), QSizeF(flyout->size()));
    }

    void overflowAnswersEveryClick_data()
    {
        QTest::addColumn<QVariantMap>("settings");
        QTest::addColumn<QString>("edge");
        QTest::newRow("raye") << QVariantMap{} << u"bottom"_s;
        QTest::newRow("tiles") << QVariantMap{{u"windows10"_s, true}} << u"bottom"_s;
        QTest::newRow("glass") << QVariantMap{{u"windows7"_s, true}} << u"bottom"_s;
        QTest::newRow("retro") << QVariantMap{{u"windows7"_s, true}, {u"retro"_s, true}} << u"bottom"_s;
        QTest::newRow("window names") << QVariantMap{{u"combine"_s, u"never"_s}} << u"bottom"_s;
        QTest::newRow("tiles, window names") << QVariantMap{{u"windows10"_s, true}, {u"combine"_s, u"never"_s}} << u"bottom"_s;
        QTest::newRow("glass, window names") << QVariantMap{{u"windows7"_s, true}, {u"combine"_s, u"never"_s}} << u"bottom"_s;
        QTest::newRow("small icons") << QVariantMap{{u"smallButtons"_s, u"always"_s}} << u"bottom"_s;
        QTest::newRow("top") << QVariantMap{} << u"top"_s;
        QTest::newRow("left") << QVariantMap{} << u"left"_s;
        QTest::newRow("right") << QVariantMap{} << u"right"_s;
    }

    // a real press and release on the "..." button: it opens the flyout, the
    // next one closes it, however long the button is held
    void overflowAnswersEveryClick()
    {
        QFETCH(QVariantMap, settings);
        QFETCH(QString, edge);
        const bool side = edge == u"left"_s || edge == u"right"_s;
        QVariantList many;
        for (int i = 0; i < 20; ++i)
            many << app(u"App %1"_s.arg(i), u"app%1"_s.arg(i));
        auto v = view(settings, many, side ? 48 : 400, edge, side ? 400 : 48);
        QVERIFY(v);
        QQuickItem *more = v->bar->findChild<QQuickItem *>(u"overflowButton"_s);
        QVERIFY(more);
        QTRY_VERIFY(more->isVisible());
        QTest::qWait(300);
        // the far end of the last app before it is still that app's
        const int before = v->bar->property("visibleCount").toInt() - 1;
        QVERIFY(before >= 0);
        QQuickItem *app = button(v.get(), before);
        const QPointF end = side ? QPointF(app->width() / 2, app->height() - 1) : QPointF(app->width() - 1, app->height() / 2);
        for (const QPointF &at : {QPointF(app->width() / 2, app->height() / 2), end}) {
            v->fixture->setProperty("calls", QStringList());
            QTest::mouseClick(v->window, Qt::LeftButton, {}, app->mapToScene(at).toPoint());
            QCOMPARE(calls(v.get()), QStringList{u"activate %1"_s.arg(before)});
            QTest::qWait(50);
            QVERIFY2(!flyoutOf(v.get()), "the click on the last app opened the flyout");
        }
        v->fixture->setProperty("calls", QStringList());
        const auto press = [&] { return more->mapToScene(QPointF(more->width() / 2, more->height() / 2)).toPoint(); };
        for (const int held : {10, 400, 120}) {
            QVERIFY(!flyoutOf(v.get()));
            QTest::mousePress(v->window, Qt::LeftButton, {}, press());
            QTest::qWait(held);
            QTest::mouseRelease(v->window, Qt::LeftButton, {}, press());
            QTRY_VERIFY2(flyoutOf(v.get()), "the click did not open the flyout");
            // it stays
            QTest::qWait(400);
            QVERIFY2(flyoutOf(v.get()), "the flyout closed by itself");
            QTest::mousePress(v->window, Qt::LeftButton, {}, press());
            QTest::qWait(held);
            QTest::mouseRelease(v->window, Qt::LeftButton, {}, press());
            QTest::qWait(400);
            QVERIFY2(!flyoutOf(v.get()), "the second click did not close the flyout");
        }
        // a click on an app there does what it does on the taskbar, and closes
        QTest::mouseClick(v->window, Qt::LeftButton, {}, press());
        QTRY_VERIFY(flyoutOf(v.get()));
        QTest::qWait(300);
        QQuickItem *last = popupItem(v.get(), "title", u"App 19"_s);
        QVERIFY(last && last->window() == flyoutOf(v.get()));
        QTest::mouseClick(last->window(), Qt::LeftButton, {}, last->mapToScene(QPointF(20, 20)).toPoint());
        QCOMPARE(calls(v.get()), QStringList{u"activate 19"_s});
        QTRY_VERIFY(!flyoutOf(v.get()));
        // Escape closes it too
        QTest::mouseClick(v->window, Qt::LeftButton, {}, press());
        QTRY_VERIFY(flyoutOf(v.get()));
        QTest::keyClick(flyoutOf(v.get()), Qt::Key_Escape);
        QTRY_VERIFY(!flyoutOf(v.get()));
    }

    void smallButtons()
    {
        auto v = view({{u"smallButtons"_s, u"always"_s}}, {app(u"Kate"_s, u"org.kde.kate"_s)});
        QVERIFY(v);
        QVERIFY(v->bar->property("small").toBool());
        QCOMPARE(button(v.get(), 0)->width(), 32.0);
        QCOMPARE(button(v.get(), 0)->height(), 32.0);
        QCOMPARE(button(v.get(), 0)->property("iconSize").toInt(), 16);
    }

    void audioStreamsOfAnApp()
    {
        const auto ids = [this](const QString &task, const QString &matched = u"{}"_s) {
            const QJSValue r = m_js.evaluate(uR"((function(task, matched) {
                const streams = [
                    { id: "firefox", pid: 500, appName: "Firefox", portalAppId: "" },
                    { id: "chromium", pid: 610, appName: "Chromium", portalAppId: "" },
                    { id: "spotify", pid: 700, appName: "Spotify", portalAppId: "com.spotify.Client" },
                    { id: "mpv", pid: 800, appName: "mpv", portalAppId: "" }
                ]
                const found = streamsOf(streams, task, pid => pid === 610 ? 600 : 1, matched)
                return found.map(s => s.id).join(" ") + "|" + Object.keys(matched).join(" ")
            }))"_s).call({m_js.evaluate(u"(" + task + u")"), m_js.evaluate(u"(" + matched + u")")});
            return r.toString();
        };
        QCOMPARE(ids(u"{ appId: 'firefox', appName: 'Firefox', pids: [500] }"_s), u"firefox|Firefox"_s);
        QCOMPARE(ids(u"{ appId: 'chromium', appName: 'Chromium', pids: [600] }"_s), u"chromium|Chromium"_s);
        QCOMPARE(ids(u"{ appId: 'com.spotify.Client', appName: 'Spotify', pids: [9] }"_s), u"spotify|"_s);
        QCOMPARE(ids(u"{ appId: 'mpv', appName: 'mpv', pids: [9] }"_s), u"mpv|"_s);
        QCOMPARE(ids(u"{ appId: 'players', appName: 'Players', pids: [500, 800] }"_s), u"firefox mpv|Players"_s);
        QCOMPARE(ids(u"{ appId: 'firefox', appName: 'Firefox', pids: [9] }"_s, u"{ Firefox: true }"_s), u"|Firefox"_s);
        QCOMPARE(ids(u"{ appId: 'kate', appName: 'Kate', pids: [9] }"_s), u"|"_s);
        QCOMPARE(ids(u"{ appId: '', appName: '', pids: [] }"_s), u"|"_s);
    }

    void audioStateOfAnApp()
    {
        const auto state = [this](const QString &streams) {
            const QJSValue r = m_js.evaluate(u"JSON.stringify(audioState(" + streams + u", 65536))");
            return r.toString();
        };
        QCOMPARE(state(u"[]"_s), u"null"_s);
        QCOMPARE(state(u"[{ volume: 65536, muted: false, corked: true }]"_s), u"null"_s);
        QCOMPARE(state(u"[{ volume: 26214, muted: false, corked: false }]"_s), u"{\"volume\":40,\"muted\":false}"_s);
        QCOMPARE(state(u"[{ volume: 32768, muted: true, corked: false }, { volume: 65536, muted: false, corked: true }]"_s),
                 u"{\"volume\":100,\"muted\":false}"_s);
        QCOMPARE(state(u"[{ volume: 32768, muted: true, corked: false }, { volume: 6554, muted: true, corked: false }]"_s),
                 u"{\"volume\":50,\"muted\":true}"_s);
        QCOMPARE(state(u"[{ volume: 98304, muted: false, corked: false }]"_s), u"{\"volume\":150,\"muted\":false}"_s);
        QCOMPARE(call("streamVolume", {50, 65536}).toInt(), 32768);
        QCOMPARE(call("streamVolume", {100, 65536}).toInt(), 65536);
        QCOMPARE(call("streamVolume", {150, 65536}).toInt(), 65536);
        QCOMPARE(call("streamVolume", {-3, 65536}).toInt(), 0);
    }

    void volumeRow()
    {
        QQmlEngine engine;
        engine.addImportPath(QStringLiteral(RAYE_THEME_QML_DIR));
        engine.addImportPath(QStringLiteral(RAYE_SHELL_QML_DIR));
        KLocalization::setupLocalizedContext(&engine);
        QQmlComponent c(&engine, QUrl::fromLocalFile(QStringLiteral(RAYE_TASKBAR_DIR "/contents/ui/VolumeRow.qml")));
        std::unique_ptr<QObject> o(c.create());
        QVERIFY2(o, qPrintable(c.errorString()));
        auto *row = qobject_cast<QQuickItem *>(o.get());
        QVERIFY(row);
        QQuickWindow window;
        window.resize(200, 32);
        row->setParentItem(window.contentItem());
        row->setSize(QSizeF(200, 32));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        auto *speaker = row->findChild<QQuickItem *>(u"muteApp"_s);
        auto *slider = row->findChild<QQuickItem *>(u"appVolume"_s);
        auto *percent = row->findChild<QQuickItem *>(u"appVolumePercent"_s);
        QVERIFY(speaker && slider && percent);

        row->setProperty("volume", 40);
        QCOMPARE(slider->property("value").toReal(), 40.0);
        QCOMPARE(percent->property("text").toString(), u"40%"_s);
        QCOMPARE(speaker->property("toolTipText").toString(), u"Mute"_s);
        row->setProperty("muted", true);
        QCOMPARE(speaker->property("toolTipText").toString(), u"Unmute"_s);
        QCOMPARE(percent->property("text").toString(), u"40%"_s);
        row->setProperty("volume", 130);
        QCOMPARE(slider->property("value").toReal(), 100.0);
        QCOMPARE(percent->property("text").toString(), u"130%"_s);

        QSignalSpy mute(row, SIGNAL(muteClicked()));
        QTest::mouseClick(&window, Qt::LeftButton, {}, speaker->mapToScene(QPointF(16, 16)).toPoint());
        QCOMPARE(mute.count(), 1);

        QSignalSpy moved(row, SIGNAL(moved(int)));
        const QPoint quarter = slider->mapToScene(QPointF(slider->width() / 4, slider->height() / 2)).toPoint();
        QTest::mousePress(&window, Qt::LeftButton, {}, quarter);
        QVERIFY(row->property("pressed").toBool());
        QTRY_VERIFY(moved.count() > 0);
        const int value = moved.last().at(0).toInt();
        QVERIFY2(value > 10 && value < 40, qPrintable(QString::number(value)));
        QCOMPARE(percent->property("text").toString(), QString::number(value) + u"%"_s);
        QTest::mouseRelease(&window, Qt::LeftButton, {}, quarter);
        QVERIFY(!row->property("pressed").toBool());
        QCOMPARE(slider->property("value").toReal(), 100.0);
    }

    // an arrow key goes on from where the volume is, not from the bottom
    void volumeByKey()
    {
        QQmlEngine engine;
        engine.addImportPath(QStringLiteral(RAYE_THEME_QML_DIR));
        engine.addImportPath(QStringLiteral(RAYE_SHELL_QML_DIR));
        KLocalization::setupLocalizedContext(&engine);
        for (const char *file : {RAYE_TASKBAR_DIR "/contents/ui/VolumeRow.qml"}) {
            QQmlComponent c(&engine, QUrl::fromLocalFile(QString::fromUtf8(file)));
            std::unique_ptr<QObject> o(c.create());
            QVERIFY2(o, qPrintable(c.errorString()));
            auto *row = qobject_cast<QQuickItem *>(o.get());
            QVERIFY(row);
            QQuickWindow window;
            window.resize(320, 48);
            row->setParentItem(window.contentItem());
            row->setSize(QSizeF(320, 48));
            row->setProperty(row->property("volume").isValid() ? "volume" : "value", 40);
            window.show();
            window.requestActivate();
            QVERIFY(QTest::qWaitForWindowActive(&window));
            QQuickItem *slider = nullptr;
            for (QQuickItem *i : row->findChildren<QQuickItem *>()) {
                if (i->property("stepSize").isValid())
                    slider = i;
            }
            QVERIFY2(slider, file);
            QCOMPARE(slider->property("value").toReal(), 40.0);
            slider->forceActiveFocus();
            QTest::keyPress(&window, Qt::Key_Right);
            const qreal after = slider->property("value").toReal();
            QTest::keyRelease(&window, Qt::Key_Right);
            QVERIFY2(after > 40 && after < 60, qPrintable(QStringLiteral("%1: %2").arg(QString::fromUtf8(file)).arg(after)));
        }
    }

    // An app to the left closes while the menu is open: every entry still
    // acts on the app the menu was opened for, not on its neighbour.
    void menuKeepsItsApp_data()
    {
        QTest::addColumn<QString>("entry");
        QTest::addColumn<QString>("expected");
        QTest::newRow("end task") << u"End task"_s << u"endTask kate"_s;
        QTest::newRow("close window") << u"Close window"_s << u"close kate"_s;
    }

    void menuKeepsItsApp()
    {
        QFETCH(QString, entry);
        QFETCH(QString, expected);
        auto v = view({}, {app(u"Files"_s, u"files"_s), app(u"Kate"_s, u"kate"_s), app(u"Firefox"_s, u"firefox"_s)});
        QVERIFY(v);
        QMetaObject::invokeMethod(v->bar, "openJumpList", Q_ARG(QVariant, 1));
        QTRY_VERIFY(popupItem(v.get(), "text", entry));
        closeApp(v.get(), 0);
        QTest::qWait(50);
        QQuickItem *row = popupItem(v.get(), "text", entry);
        QVERIFY2(row, "the menu closed although its app is still there");
        QMetaObject::invokeMethod(row, "triggered");
        QCOMPARE(calls(v.get()), QStringList{expected});
    }

    void menuUnpinsItsApp()
    {
        auto v = view({}, {app(u"Files"_s, u"files"_s), app(u"Kate"_s, u"kate"_s, {{u"IsLauncher"_s, true}, {u"IsWindow"_s, false}}),
                           app(u"Firefox"_s, u"firefox"_s, {{u"IsLauncher"_s, true}, {u"IsWindow"_s, false}})});
        QVERIFY(v);
        QMetaObject::invokeMethod(v->bar, "openJumpList", Q_ARG(QVariant, 1));
        QTRY_VERIFY(popupItem(v.get(), "text", u"Unpin from taskbar"_s));
        closeApp(v.get(), 0);
        QTest::qWait(50);
        QQuickItem *row = popupItem(v.get(), "text", u"Unpin from taskbar"_s);
        QVERIFY(row);
        QMetaObject::invokeMethod(row, "triggered");
        QCOMPARE(calls(v.get()), QStringList{u"togglePin kate"_s});
    }

    void menuClosesWithItsApp()
    {
        auto v = view({}, {app(u"Files"_s, u"files"_s), app(u"Kate"_s, u"kate"_s), app(u"Firefox"_s, u"firefox"_s)});
        QVERIFY(v);
        QMetaObject::invokeMethod(v->bar, "openJumpList", Q_ARG(QVariant, 1));
        QTRY_VERIFY(popupItem(v.get(), "text", u"Close window"_s));
        QQuickItem *row = popupItem(v.get(), "text", u"Close window"_s);
        closeApp(v.get(), 1);
        // a click before the menu had time to go
        QMetaObject::invokeMethod(row, "triggered");
        QCOMPARE(calls(v.get()), QStringList());
        QTRY_VERIFY(!v->bar->property("menuOpen").toBool());
    }

    void previewKeepsItsWindow()
    {
        auto v = view({}, {app(u"Files"_s, u"files"_s), app(u"Kate"_s, u"kate"_s), app(u"Firefox"_s, u"firefox"_s)});
        QVERIFY(v);
        // the buttons slide to their places first
        // on the button's left part: still over it once it has slid left
        const QPointF kate((1000 - 3 * 44) / 2 + 44 + 12, 24);
        QTRY_VERIFY(button(v.get(), 1)->contains(button(v.get(), 1)->mapFromScene(kate)));
        QTest::qWait(300);
        QTest::mouseMove(v->window, QPoint(2, 2));
        QTest::mouseMove(v->window, kate.toPoint());
        QTRY_VERIFY(popupItem(v.get(), "objectName", u"closeWindow"_s));
        QVERIFY(popupItem(v.get(), "text", u"kate"_s));
        // above its button, also once that has slid to its new place
        const auto off = [&] {
            QQuickItem *card = popupItem(v.get(), "text", u"kate"_s);
            QQuickItem *b = nullptr;
            for (int i = 0; !b && i < 3; ++i) {
                QQuickItem *one = button(v.get(), i);
                if (one && one->property("title").toString() == u"Kate"_s)
                    b = one;
            }
            return card && b ? qRound(card->window()->x() - b->mapToGlobal(QPointF(0, 0)).x()) : -10000;
        };
        const int before = off();
        QVERIFY(before != -10000);
        closeApp(v.get(), 0);
        QTest::qWait(400);
        // the button may stand on half a pixel
        QVERIFY2(qAbs(off() - before) <= 1, qPrintable(QString::number(off()) + u' ' + QString::number(before)));
        QQuickItem *close = popupItem(v.get(), "objectName", u"closeWindow"_s);
        QVERIFY(close);
        QMetaObject::invokeMethod(close, "clicked");
        QCOMPARE(calls(v.get()), QStringList{u"close kate"_s});
    }

    // The first button at the left end: the preview stays on the screen. In a
    // plain window, as the panel is: QML does not see its screen.
    void previewStaysOnTheScreen()
    {
        auto v = view({{u"alignment"_s, u"left"_s}}, {app(u"Files"_s, u"files"_s), app(u"Kate"_s, u"kate"_s)});
        QVERIFY(v);
        QQuickWindow panel;
        panel.setGeometry(v->window->geometry());
        v->bar->setParentItem(panel.contentItem());
        panel.setPosition(panel.screen()->geometry().topLeft() + QPoint(0, 400));
        panel.show();
        QVERIFY(QTest::qWaitForWindowExposed(&panel));
        QTest::qWait(300);
        const QPoint files = button(v.get(), 0)->mapToScene(QPointF(12, 24)).toPoint();
        QTest::mouseMove(&panel, QPoint(900, 2));
        QTest::mouseMove(&panel, files);
        QTRY_VERIFY(popupItem(v.get(), "text", u"files"_s));
        const QWindow *preview = popupItem(v.get(), "text", u"files"_s)->window();
        const int left = preview->x(), edge = panel.screen()->geometry().left();
        v->bar->setParentItem(v->window->contentItem());
        QVERIFY2(left >= edge, qPrintable(QString::number(left)));
    }

    // the button under the preview is gone: the preview goes too
    void previewClosesWithItsButton()
    {
        auto v = view({}, {app(u"Files"_s, u"files"_s), app(u"Kate"_s, u"kate"_s), app(u"Firefox"_s, u"firefox"_s)});
        QVERIFY(v);
        // on the button's left part: still over it once it has slid left
        const QPointF kate((1000 - 3 * 44) / 2 + 44 + 12, 24);
        QTRY_VERIFY(button(v.get(), 1)->contains(button(v.get(), 1)->mapFromScene(kate)));
        QTest::qWait(300);
        QTest::mouseMove(v->window, QPoint(2, 2));
        QTest::mouseMove(v->window, kate.toPoint());
        QTRY_VERIFY(popupItem(v.get(), "objectName", u"closeWindow"_s));
        QTest::mouseMove(v->window, QPoint(2, 2));
        QMetaObject::invokeMethod(v->fixture.get(), "remake");
        QTRY_VERIFY_WITH_TIMEOUT(!popupItem(v.get(), "objectName", u"closeWindow"_s), 200);
    }

    // the windows that opened after the menu are not in it
    void findTask()
    {
        const QJSValue make = m_js.evaluate(u"(function(target, rows) { return findTask(target, { taskAt: i => rows[i] || null }) })"_s);
        const auto find = [&](const char *target, const char *rows) {
            const QJSValue r = make.call({m_js.evaluate(QString(u'(' + QLatin1String(target) + u')')), m_js.evaluate(QLatin1String(rows))});
            if (r.isNull())
                return u"gone"_s;
            QStringList out{r.property(u"row"_s).toString()};
            for (int i = 0; i < r.property(u"windows"_s).property(u"length"_s).toInt(); ++i)
                out << r.property(u"windows"_s).property(i).property(u"id"_s).toString();
            return out.join(u' ');
        };
        const char *two = "{ app: 'a', windows: [{ id: '1' }, { id: '2' }] }";
        QCOMPARE(find(two, "[{ app: 'b', windows: [{ id: '9' }] }, { app: 'a', windows: [{ id: '1' }, { id: '2' }, { id: '3' }] }]"), u"1 1 2"_s);
        QCOMPARE(find(two, "[{ app: 'a', windows: [{ id: '2' }] }]"), u"0 2"_s);
        // the same app with other windows, or only its pin, is not it
        QCOMPARE(find(two, "[{ app: 'a', windows: [{ id: '3' }] }, { app: 'a', windows: [] }]"), u"gone"_s);
        QCOMPARE(find("{ app: 'a', windows: [] }", "[{ app: 'b', windows: [] }, { app: 'a', windows: [] }]"), u"1"_s);
        QCOMPARE(find("{ app: '', windows: [] }", "[{ app: '', windows: [] }]"), u"gone"_s);
        QCOMPARE(find("{ app: 'a', windows: [{ id: '' }] }", "[{ app: 'a', windows: [{ id: '' }] }]"), u"gone"_s);
    }

    void french()
    {
        // the stub of the overflow flyout and the button names are translated
        QFile po(QStringLiteral(RAYE_SHELL_PO_DIR "/fr/raye_shell_taskbar.po"));
        QVERIFY(po.open(QIODevice::ReadOnly));
        const QString text = QString::fromUtf8(po.readAll());
        QVERIFY(text.contains(u"msgid \"Show more apps\""_s));
        QVERIFY(text.contains(u"msgstr \"Afficher plus d’applications\""_s));
    }
};

QTEST_MAIN(TestTaskbar)

#include "tst_taskbar.moc"
