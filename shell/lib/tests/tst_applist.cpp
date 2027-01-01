// An app list without a single app: Start has it made again, once.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "applist.h"

#include <KServiceGroup>
#include <KSycoca>

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class TestAppList : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_dir.isValid());
        if (QStandardPaths::findExecutable(u"kbuildsycoca6"_s).isEmpty())
            QSKIP("no kbuildsycoca6 here");
        QDir root(m_dir.path());
        for (const char *sub : {"home", "config/menus", "data/applications"})
            QVERIFY(root.mkpath(QLatin1String(sub)));
        qputenv("HOME", root.filePath(u"home"_s).toUtf8());
        qputenv("XDG_CACHE_HOME", root.filePath(u"home/cache"_s).toUtf8());
        qputenv("XDG_CONFIG_HOME", root.filePath(u"home/config"_s).toUtf8());
        qputenv("XDG_DATA_HOME", root.filePath(u"home/data"_s).toUtf8());
        qputenv("XDG_CONFIG_DIRS", root.filePath(u"config"_s).toUtf8());
        qputenv("XDG_DATA_DIRS", root.filePath(u"data"_s).toUtf8());
        qunsetenv("XDG_MENU_PREFIX");
        write(u"data/applications/one.desktop"_s, "[Desktop Entry]\nType=Application\nName=One\nExec=true\n");
        write(u"config/menus/raye-applications.menu"_s,
              "<Menu><Name>Applications</Name><DefaultAppDirs/><Include><All/></Include></Menu>");
    }

    void emptyIsMadeAgainOnceAndOnlyOnce()
    {
        // by a program that does not know Raye's menu
        QCOMPARE(QProcess::execute(u"kbuildsycoca6"_s, {u"--noincremental"_s}), 0);
        QVERIFY(AppList::isEmpty());

        AppList list;
        QSignalSpy done(&list, &AppList::rebuilt);
        QVERIFY(list.rebuildIfEmpty());
        // Start opened again while it is being made
        QVERIFY(!list.rebuildIfEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 20000);
        QTRY_VERIFY(!AppList::isEmpty());
        QVERIFY(!list.rebuildIfEmpty());

        // empty again: no second time in this session
        QCOMPARE(QProcess::execute(u"kbuildsycoca6"_s, {u"--noincremental"_s}), 0);
        QTRY_VERIFY(AppList::isEmpty());
        QVERIFY(!list.rebuildIfEmpty());
    }

private:
    void write(const QString &name, const QByteArray &text)
    {
        QFile f(m_dir.filePath(name));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(text);
    }
    QTemporaryDir m_dir;
};

QTEST_GUILESS_MAIN(TestAppList)
#include "tst_applist.moc"
