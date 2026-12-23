// SPDX-License-Identifier: GPL-3.0-or-later
#include "watched.h"

#include <QTest>

#include <csignal>
#include <unistd.h>

class TestWatched : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void aNormalEndNeedsNothing()
    {
        int calls = 0;
        QCOMPARE(runWatched([] { return 3; }, [&] { ++calls; }), 3);
        QCOMPARE(calls, 0);
    }

    void aKilledBarIsCleanedUp_data()
    {
        QTest::addColumn<int>("signal");
        QTest::newRow("killed") << SIGKILL;
        QTest::newRow("crashed") << SIGSEGV;
        QTest::newRow("ended by the system") << SIGTERM;
    }
    void aKilledBarIsCleanedUp()
    {
        QFETCH(int, signal);
        int calls = 0;
        const auto die = [signal] {
            std::signal(signal, SIG_DFL);
            ::kill(::getpid(), signal);
            ::pause();
            return 0;
        };
        QCOMPARE(runWatched(die, [&] { ++calls; }), 1);
        QCOMPARE(calls, 1);
    }

    // signing out ends both processes: the one that waits comes last
    void theWaitingProcessOutlivesTheBar()
    {
        int calls = 0;
        const auto endBoth = [] {
            ::kill(::getppid(), SIGTERM);
            ::kill(::getpid(), SIGKILL);
            return 0;
        };
        QCOMPARE(runWatched(endBoth, [&] { ++calls; }), 1);
        QCOMPARE(calls, 1);
    }
};

QTEST_GUILESS_MAIN(TestWatched)
#include "tst_watched.moc"
