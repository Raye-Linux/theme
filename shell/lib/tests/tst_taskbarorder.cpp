// One order of the apps for every taskbar: a button dragged on one moves on
// the others, is saved at once, and an app opened again finds its place.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "shellsettings.h"
#include "taskbarmodel.h"
#include "taskbarorder.h"

#include <KConfig>
#include <KConfigGroup>

#include <QAbstractItemModelTester>
#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <QTest>
#include <QUrl>

using namespace Qt::StringLiterals;

// A bar's own tasks model: rows in the order they came, as Plasma's.
class Tasks : public QStandardItemModel
{
    Q_OBJECT
    Q_PROPERTY(QStringList launcherList MEMBER launcherList)

public:
    enum Role { Url = Qt::UserRole + 1, App, HasPin, Windows };
    QStringList launcherList;

    QHash<int, QByteArray> roleNames() const override
    {
        return {{Url, "LauncherUrlWithoutIcon"}, {App, "AppId"}, {HasPin, "HasLauncher"}, {Windows, "WinIdList"}};
    }
    Q_INVOKABLE int launcherPosition(const QUrl &url) const
    {
        // the browser's window names another file than its pin
        return int(launcherList.indexOf(url.toString().replace(u"firefox-esr"_s, u"firefox"_s)));
    }

    void open(const QString &app, const QString &window = {}, int at = -1)
    {
        auto *item = new QStandardItem(app);
        item->setData(QUrl(u"applications:"_s + app + u".desktop"_s), Url);
        item->setData(app, App);
        if (!window.isEmpty())
            item->setData(QVariantList{window}, Windows);
        insertRow(at < 0 ? rowCount() : at, item);
    }
    void close(const QString &app)
    {
        for (int i = rowCount() - 1; i >= 0; --i) {
            if (item(i)->text() == app)
                removeRow(i);
        }
    }
};

struct Bar {
    explicit Bar(ShellSettings *settings, const QStringList &apps)
    {
        for (const QString &app : apps)
            tasks.open(app);
        model.setSettings(settings);
        model.setSourceModel(&tasks);
    }
    QString shown() const
    {
        QStringList out;
        for (int i = 0; i < model.count(); ++i)
            out << model.data(model.index(i), Tasks::App).toString();
        return out.join(u' ');
    }
    Tasks tasks;
    TaskbarModel model;
    QAbstractItemModelTester check{&model, QAbstractItemModelTester::FailureReportingMode::QtTest};
};

class TestTaskbarOrder : public QObject
{
    Q_OBJECT

private:
    int m_n = 0;
    QString m_file;

    void write(const QByteArray &apps)
    {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
        QVERIFY(QDir().mkpath(dir));
        m_file = dir + u"/rayeordertest-%1-%2rc"_s.arg(QCoreApplication::applicationPid()).arg(++m_n);
        QFile f(m_file);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("[Taskbar]\n" + apps);
    }
    // a session: what it reads is what the last one left in the file
    std::unique_ptr<ShellSettings> session() const
    {
        return std::make_unique<ShellSettings>(KSharedConfig::openConfig(QFileInfo(m_file).fileName(), KConfig::SimpleConfig));
    }
    QString onDisk(const char *key) const
    {
        const KConfig file(m_file, KConfig::SimpleConfig);
        return file.group(u"Taskbar"_s).readEntry(key, QStringList()).join(u' ');
    }

private Q_SLOTS:
    void init()
    {
        write("Pinned=a.desktop,b.desktop,c.desktop\n");
    }
    void cleanup()
    {
        QFile::remove(m_file);
    }

    void dragShowsOnEveryBar_data()
    {
        QTest::addColumn<int>("from");
        QTest::addColumn<int>("to");
        QTest::addColumn<QString>("shown");
        QTest::addColumn<QString>("pinned");
        QTest::newRow("pinned to the front") << 2 << 0 << u"c a b x y"_s << u"c.desktop a.desktop b.desktop"_s;
        QTest::newRow("pinned to the end") << 0 << 4 << u"b c x y a"_s << u"b.desktop c.desktop a.desktop"_s;
        QTest::newRow("pinned past an open one") << 1 << 3 << u"a c x b y"_s << u"a.desktop c.desktop b.desktop"_s;
        QTest::newRow("open one to the front") << 3 << 0 << u"x a b c y"_s << u"a.desktop b.desktop c.desktop"_s;
        QTest::newRow("open ones swapped") << 3 << 4 << u"a b c y x"_s << u"a.desktop b.desktop c.desktop"_s;
    }
    void dragShowsOnEveryBar()
    {
        QFETCH(int, from);
        QFETCH(int, to);
        QFETCH(QString, shown);
        QFETCH(QString, pinned);
        for (const int dragged : {0, 1}) {
            write("Pinned=a.desktop,b.desktop,c.desktop\n");
            const auto settings = session();
            const QStringList apps{u"a"_s, u"b"_s, u"c"_s, u"x"_s, u"y"_s};
            Bar bars[] = {Bar(settings.get(), apps), Bar(settings.get(), apps)};
            QCOMPARE(bars[dragged].model.move(from, to), to);
            QCOMPARE(bars[0].shown(), shown);
            QCOMPARE(bars[1].shown(), shown);
            // on the disk before anything else can happen
            QCOMPARE(onDisk("Pinned"), pinned);
            QCOMPARE(onDisk("AppsOrder"), shown);
            const auto next = session();
            QCOMPARE(Bar(next.get(), apps).shown(), shown);
        }
    }

    // every write wakes all that follow rayeshellrc: one for a drop, none
    // for a sign-in, apps that open and close, or a file read again
    void writesOnlyWhatChanged()
    {
        const auto settings = session();
        QSignalSpy writes(settings.get(), &ShellSettings::changed);
        const QStringList apps{u"a"_s, u"b"_s, u"c"_s, u"x"_s, u"y"_s};
        Bar one(settings.get(), {});
        Bar two(settings.get(), {});
        for (const QString &app : apps) {
            one.tasks.open(app);
            two.tasks.open(app, {}, 0);
        }
        settings->reload();
        one.tasks.close(u"x"_s);
        one.tasks.open(u"x"_s);
        QCOMPARE(writes.count(), 0);
        QCOMPARE(two.shown(), one.shown());

        one.model.move(2, 0);
        QCOMPARE(writes.count(), 1);
        two.model.move(4, 1);
        QCOMPARE(writes.count(), 2);
        settings->reload();
        one.model.move(1, 1);
        QCOMPARE(writes.count(), 2);
        // the next sign-in, with the order he made
        const auto next = session();
        QSignalSpy later(next.get(), &ShellSettings::changed);
        Bar again(next.get(), apps);
        next->reload();
        QCOMPARE(later.count(), 0);
        QCOMPARE(again.shown(), one.shown());
    }

    // the rows slide: they are moved, not taken out and put back
    void aDragOnlyMovesOneRow()
    {
        const auto settings = session();
        Bar bar(settings.get(), {u"a"_s, u"b"_s, u"c"_s, u"x"_s});
        QSignalSpy moves(&bar.model, &QAbstractItemModel::rowsMoved);
        QSignalSpy resets(&bar.model, &QAbstractItemModel::modelReset);
        QSignalSpy removals(&bar.model, &QAbstractItemModel::rowsRemoved);
        bar.model.move(0, 3);
        bar.model.move(3, 1);
        QCOMPARE(moves.count(), 2);
        QCOMPARE(resets.count() + removals.count(), 0);
        QCOMPARE(bar.model.sourceRow(1), 0);
        QCOMPARE(bar.model.sourceRow(9), -1);
    }

    void openedAgainInItsPlace()
    {
        const auto settings = session();
        Bar one(settings.get(), {u"a"_s, u"b"_s, u"c"_s, u"x"_s, u"y"_s});
        Bar two(settings.get(), {u"a"_s, u"b"_s, u"c"_s, u"x"_s, u"y"_s});
        one.model.move(4, 1);
        for (Bar *bar : {&one, &two})
            bar->tasks.close(u"y"_s);
        QCOMPARE(two.shown(), u"a b c x"_s);
        for (Bar *bar : {&one, &two})
            bar->tasks.open(u"y"_s);
        QCOMPARE(one.shown(), u"a y b c x"_s);
        QCOMPARE(two.shown(), u"a y b c x"_s);
        // one never dragged goes to the end, as before
        for (Bar *bar : {&one, &two})
            bar->tasks.open(u"new"_s);
        for (Bar *bar : {&one, &two})
            bar->tasks.open(u"newer"_s);
        for (Bar *bar : {&one, &two})
            bar->tasks.close(u"new"_s);
        for (Bar *bar : {&one, &two})
            bar->tasks.open(u"new"_s, {}, 0);
        QCOMPARE(one.shown(), u"a y b c x newer new"_s);
        QCOMPARE(two.shown(), one.shown());
    }

    // the bars got the open apps in another order when the session started
    void barsAgreeOnOpenApps()
    {
        const auto settings = session();
        Bar one(settings.get(), {u"a"_s, u"b"_s, u"c"_s, u"x"_s, u"y"_s});
        Bar two(settings.get(), {u"y"_s, u"a"_s, u"x"_s, u"b"_s, u"c"_s});
        QCOMPARE(two.shown(), one.shown());
        // a bar with its own windows only
        Bar own(settings.get(), {u"y"_s, u"x"_s});
        QCOMPARE(own.shown(), u"x y"_s);
        own.model.move(1, 0);
        QCOMPARE(one.shown(), u"a b c y x"_s);
        QCOMPARE(onDisk("Pinned"), u""_s + u"a.desktop b.desktop c.desktop"_s);
    }

    void aBarAddedOrTakenAway()
    {
        const auto settings = session();
        const QStringList apps{u"a"_s, u"b"_s, u"c"_s, u"x"_s};
        Bar one(settings.get(), apps);
        {
            Bar two(settings.get(), apps);
            two.model.move(3, 0);
        }
        QCOMPARE(one.shown(), u"x a b c"_s);
        QCOMPARE(Bar(settings.get(), apps).shown(), u"x a b c"_s);
        settings->reload();
        QCOMPARE(one.shown(), u"x a b c"_s);
    }

    void pinsChangedElsewhere()
    {
        const auto settings = session();
        Bar one(settings.get(), {u"a"_s, u"b"_s, u"c"_s, u"x"_s});
        one.model.move(3, 1);
        QCOMPARE(one.shown(), u"a x b c"_s);
        // other pins first: the open app keeps its place
        settings->setTaskbarPinned({u"c.desktop"_s, u"b.desktop"_s, u"a.desktop"_s});
        QCOMPARE(one.shown(), u"c x b a"_s);
        // the open app pinned from Start, which adds at the end
        settings->setTaskbarPinned({u"c.desktop"_s, u"b.desktop"_s, u"a.desktop"_s, u"x.desktop"_s});
        QCOMPARE(one.shown(), u"c x b a"_s);
        QCOMPARE(onDisk("Pinned"), u"c.desktop x.desktop b.desktop a.desktop"_s);
        // a new one after the pin before it
        settings->setTaskbarPinned({u"c.desktop"_s, u"n.desktop"_s, u"x.desktop"_s, u"b.desktop"_s, u"a.desktop"_s});
        one.tasks.open(u"n"_s);
        QCOMPARE(one.shown(), u"c n x b a"_s);
        // unpinned and still open: it stays
        settings->setTaskbarPinned({u"n.desktop"_s, u"x.desktop"_s, u"b.desktop"_s, u"a.desktop"_s});
        QCOMPARE(one.shown(), u"c n x b a"_s);
    }

    void pinnedFromTheBar()
    {
        const auto settings = session();
        Bar one(settings.get(), {u"a"_s, u"b"_s, u"c"_s, u"x"_s});
        one.model.move(3, 1);
        one.model.setPinned({u"a.desktop"_s, u"b.desktop"_s, u"c.desktop"_s, u"x.desktop"_s});
        QCOMPARE(one.shown(), u"a x b c"_s);
        QCOMPARE(onDisk("Pinned"), u"a.desktop x.desktop b.desktop c.desktop"_s);
    }

    // Its place was the pin's: once unpinned and closed, the app opens at
    // the end, like one never pinned. However it is unpinned.
    void unpinnedLosesThePlaceOfThePin_data()
    {
        QTest::addColumn<bool>("fromTheBar");
        QTest::addColumn<bool>("open");
        QTest::newRow("bar, closed") << true << false;
        QTest::newRow("bar, open") << true << true;
        QTest::newRow("Start, closed") << false << false;
        QTest::newRow("Start, open") << false << true;
    }
    void unpinnedLosesThePlaceOfThePin()
    {
        QFETCH(bool, fromTheBar);
        QFETCH(bool, open);
        write("Pinned=a.desktop,b.desktop,c.desktop\nAppsOrder=a,b,c\n");
        const QStringList left{u"b.desktop"_s, u"c.desktop"_s};
        {
            const auto settings = session();
            Bar one(settings.get(), {u"a"_s, u"b"_s, u"c"_s, u"x"_s});
            if (fromTheBar) {
                // Plasma's model drops the button first, then tells the bar
                if (!open)
                    one.tasks.close(u"a"_s);
                one.model.setPinned(left);
            } else {
                settings->setTaskbarPinned(left);
                if (!open)
                    one.tasks.close(u"a"_s);
            }
            if (open) {
                QCOMPARE(one.shown(), u"a b c x"_s);
                one.tasks.close(u"a"_s);
            }
            one.tasks.open(u"a"_s);
            QCOMPARE(one.shown(), u"b c x a"_s);
            QCOMPARE(onDisk("Pinned"), u"b.desktop c.desktop"_s);
            one.tasks.close(u"a"_s);
        }
        // nor does it come back with the next session
        const auto settings = session();
        Bar next(settings.get(), {u"b"_s, u"c"_s, u"x"_s});
        next.tasks.open(u"a"_s);
        QCOMPARE(next.shown(), u"b c x a"_s);
    }

    // the bars drop the button while the change is still being written, as
    // the taskbar does
    void unpinnedWhileTheBarsListen_data()
    {
        QTest::addColumn<bool>("fromTheBar");
        QTest::newRow("bar") << true;
        QTest::newRow("Start") << false;
    }
    void unpinnedWhileTheBarsListen()
    {
        QFETCH(bool, fromTheBar);
        write("Pinned=a.desktop,b.desktop,c.desktop\nAppsOrder=a,b,c\n");
        const auto settings = session();
        Bar one(settings.get(), {u"a"_s, u"b"_s, u"c"_s, u"x"_s});
        Bar two(settings.get(), {u"a"_s, u"b"_s, u"c"_s, u"x"_s});
        for (Bar *bar : {&one, &two}) {
            connect(settings.get(), &ShellSettings::taskbarChanged, &bar->tasks, [bar, &settings] {
                if (!settings->taskbarPinned().contains(u"a.desktop"_s))
                    bar->tasks.close(u"a"_s);
            });
        }
        const QStringList left{u"b.desktop"_s, u"c.desktop"_s};
        if (fromTheBar)
            one.model.setPinned(left);
        else
            settings->setTaskbarPinned(left);
        QCOMPARE(one.shown(), u"b c x"_s);
        for (Bar *bar : {&one, &two})
            bar->tasks.open(u"a"_s);
        QCOMPARE(one.shown(), u"b c x a"_s);
        QCOMPARE(two.shown(), one.shown());
    }

    // closed and opened again it is an app like any other: a drag saves
    // its place with those of the rest
    void unpinnedIsForgottenOnceClosed()
    {
        const auto settings = session();
        Bar one(settings.get(), {u"a"_s, u"b"_s, u"c"_s, u"x"_s});
        one.model.setPinned({u"b.desktop"_s, u"c.desktop"_s});
        one.tasks.close(u"a"_s);
        one.tasks.open(u"a"_s);
        one.tasks.open(u"y"_s);
        QCOMPARE(one.shown(), u"b c x a y"_s);
        one.model.move(2, 0);
        QCOMPARE(one.shown(), u"x b c a y"_s);
        one.tasks.close(u"a"_s);
        one.tasks.open(u"a"_s);
        QCOMPARE(one.shown(), u"x b c a y"_s);
    }

    // dragged after it was unpinned: that place is its own
    void unpinnedThenDraggedKeepsItsPlace()
    {
        const auto settings = session();
        Bar one(settings.get(), {u"a"_s, u"b"_s, u"c"_s, u"x"_s});
        one.model.setPinned({u"b.desktop"_s, u"c.desktop"_s});
        one.model.move(0, 1);
        QCOMPARE(one.shown(), u"b a c x"_s);
        one.tasks.close(u"a"_s);
        one.tasks.open(u"a"_s);
        QCOMPARE(one.shown(), u"b a c x"_s);
    }

    // a pin whose app is not installed has no button, and is never lost
    void pinWithoutAButtonStays()
    {
        const auto settings = session();
        Bar one(settings.get(), {u"a"_s, u"c"_s, u"x"_s});
        one.model.move(1, 0);
        QCOMPARE(onDisk("Pinned"), u"c.desktop a.desktop b.desktop"_s);
    }

    void aWindowTakesThePlaceOfItsPin()
    {
        write("Pinned=a.desktop,firefox.desktop,c.desktop\n");
        const auto settings = session();
        Bar one(settings.get(), {});
        one.tasks.launcherList = QStringList{u"applications:a.desktop"_s, u"applications:firefox.desktop"_s, u"applications:c.desktop"_s};
        for (const QString &app : {u"a"_s, u"firefox"_s, u"c"_s})
            one.tasks.open(app);
        one.tasks.close(u"firefox"_s);
        auto *window = new QStandardItem(u"firefox-esr"_s);
        window->setData(QUrl(u"applications:firefox-esr.desktop"_s), Tasks::Url);
        window->setData(u"firefox-esr"_s, Tasks::App);
        window->setData(true, Tasks::HasPin);
        one.tasks.appendRow(window);
        QCOMPARE(one.shown(), u"a firefox-esr c"_s);
    }

    void windowsOfOneApp()
    {
        const auto settings = session();
        Bar bars[] = {Bar(settings.get(), {u"a"_s}), Bar(settings.get(), {u"a"_s})};
        const auto windows = [](const Bar &bar) {
            QStringList out;
            for (int i = 0; i < bar.model.count(); ++i)
                out << bar.model.data(bar.model.index(i), Tasks::Windows).toList().value(0).toString();
            return out.join(u' ');
        };
        for (Bar &bar : bars) {
            bar.tasks.open(u"x"_s, u"1"_s);
            bar.tasks.open(u"y"_s, u"2"_s);
            bar.tasks.open(u"x"_s, u"3"_s);
            bar.tasks.open(u"x"_s, u"4"_s);
        }
        QCOMPARE(windows(bars[1]), u" 1 3 4 2"_s);
        QCOMPARE(bars[0].model.move(1, 3), 3);
        QCOMPARE(windows(bars[1]), u" 3 4 1 2"_s);
        // past another app they go together
        bars[0].model.move(4, 1);
        QCOMPARE(windows(bars[0]), u" 2 3 4 1"_s);
        QCOMPARE(windows(bars[1]), u" 2 3 4 1"_s);
    }

    // a window can get its name after it opened
    void namedLate()
    {
        const auto settings = session();
        Bar one(settings.get(), {u"a"_s, u"b"_s, u"c"_s, u"x"_s});
        one.model.move(3, 0);
        one.tasks.close(u"x"_s);
        one.tasks.appendRow(new QStandardItem(u"x"_s));
        QCOMPARE(one.model.count(), 4);
        one.tasks.item(3)->setData(u"x"_s, Tasks::App);
        QCOMPARE(one.shown(), u"x a b c"_s);
    }

    void placesKeptAreLimited()
    {
        QStringList old;
        for (int i = 0; i < 300; ++i)
            old << u"old%1"_s.arg(i);
        write("Pinned=a.desktop,b.desktop\nAppsOrder=" + old.join(u',').toUtf8() + "\n");
        const auto settings = session();
        Bar one(settings.get(), {u"a"_s, u"b"_s, u"x"_s});
        one.model.move(2, 0);
        QCOMPARE(one.shown(), u"x a b"_s);
        QVERIFY(onDisk("AppsOrder").count(u' ') < 60);
    }
};

QTEST_GUILESS_MAIN(TestTaskbarOrder)
#include "tst_taskbarorder.moc"
