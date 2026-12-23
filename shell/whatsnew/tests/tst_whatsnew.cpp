#include "choices.h"
#include "news.h"
#include "readiness.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

class TestWhatsNew : public QObject
{
    Q_OBJECT

    static void finishWelcome(const QTemporaryDir &home, const QDateTime &when)
    {
        QVERIFY(QDir().mkpath(home.filePath(QStringLiteral("raye"))));
        QFile file(home.filePath(QStringLiteral("raye/welcome-done")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        QVERIFY(file.setFileTime(when, QFileDevice::FileModificationTime));
    }

private Q_SLOTS:
    void shownOncePerVersion()
    {
        QTemporaryDir home;
        QVERIFY(!Choices(home.path()).wasShown(QStringLiteral("4.0")));
        QVERIFY(Choices(home.path()).setShown(QStringLiteral("4.0")));
        QVERIFY(Choices(home.path()).wasShown(QStringLiteral("4.0")));
        QVERIFY(!Choices(home.path()).wasShown(QStringLiteral("5.0")));
        QVERIFY(!Choices(home.path()).isNever());
    }

    void neverIsForEveryVersion()
    {
        QTemporaryDir home;
        QVERIFY(Choices(home.path()).setNever());
        QVERIFY(Choices(home.path()).isNever());
    }

    void aNewAccountHasNoNews()
    {
        QTemporaryDir home;
        const QDateTime boot = QDateTime::currentDateTime().addSecs(-600);
        // the welcome is still open
        QVERIFY(Choices(home.path()).isNewAccount(boot));
        // closed five minutes ago, in this first session
        finishWelcome(home, boot.addSecs(300));
        QVERIFY(Choices(home.path()).isNewAccount(boot));
        // closed on another day
        finishWelcome(home, boot.addDays(-3));
        QVERIFY(!Choices(home.path()).isNewAccount(boot));
    }

    void aFolderThatCannotBeWrittenIsSaid()
    {
        QTemporaryDir home;
        // a file where the folder should be: works for root too
        QFile file(home.filePath(QStringLiteral("raye")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();
        QVERIFY(!Choices(home.path()).setShown(QStringLiteral("4.0")));
        QVERIFY(!Choices(home.path()).setNever());
    }

    void waitsForTheDesktop()
    {
        QVERIFY(!Readiness::canShow({}));
        QVERIFY(!Readiness::canShow({.shellRunning = true, .splashShowing = true, .locked = false}));
        QVERIFY(!Readiness::canShow({.shellRunning = true, .splashShowing = false, .locked = true}));
        QVERIFY(Readiness::canShow({.shellRunning = true, .splashShowing = false, .locked = false}));
    }

    // a point that opens nothing is on the desktop: a window opened by an
    // earlier point would lie over it
    void theDesktopComesBeforeWindows()
    {
        bool windowOpen = false;
        const auto points = News::points();
        for (const NewsPoint &point : points) {
            QVERIFY2(!windowOpen || !point.program.isEmpty(), qPrintable(point.title.toString()));
            windowOpen = windowOpen || !point.program.isEmpty();
        }
    }

    void atMostThreeShortPoints()
    {
        const auto points = News::points();
        QVERIFY(points.size() <= News::MaxPoints);
        for (const NewsPoint &point : points) {
            QVERIFY(!point.title.toString().isEmpty());
            QVERIFY(!point.text.toString().isEmpty());
            QVERIFY2(point.title.toString().size() <= 48, qPrintable(point.title.toString()));
            QVERIFY2(point.text.toString().size() <= 110, qPrintable(point.text.toString()));
            QVERIFY(!point.title.toString().contains(QLatin1Char('!')) && !point.text.toString().contains(QLatin1Char('!')));
        }
        // the units look for a file with this name
        QVERIFY(!News::version().isEmpty() && !News::version().contains(QLatin1Char('/')));
    }
};

QTEST_GUILESS_MAIN(TestWhatsNew)
#include "tst_whatsnew.moc"
