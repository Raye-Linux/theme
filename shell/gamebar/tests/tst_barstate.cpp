// What the bar says of the counter and of the recorder.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#include "barstate.h"

#include <QHash>
#include <QTest>

using namespace Qt::StringLiterals;

class TestBarState : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void theCounterIsInTheGame()
    {
        QCOMPARE(BarState::counter(false, false), u"off"_s);
        // turned off, but games opened in this session still show it
        QCOMPARE(BarState::counter(false, true), u"off"_s);
        QCOMPARE(BarState::counter(true, false), u"signin"_s);
        QCOMPARE(BarState::counter(true, true), u"on"_s);
    }

    void theRecorderIsKnownByItsTrayItem()
    {
        // the recorder puts its item on a connection of its own, so only the
        // process tells whose it is
        const QHash<QString, qint64> bus{{u":1.7"_s, 900}, {u":1.103"_s, 90}, {u"org.kde.StatusNotifierItem-90-1"_s, 90}};
        const auto pidOf = [&](const QString &service) { return bus.value(service); };
        const QString other = u":1.7/StatusNotifierItem"_s;
        QVERIFY(!BarState::records({other}, 90, pidOf));
        QVERIFY(BarState::records({other, u":1.103/StatusNotifierItem"_s}, 90, pidOf));
        QVERIFY(BarState::records({other, u"org.kde.StatusNotifierItem-90-1/StatusNotifierItem"_s}, 90, pidOf));
        // one that left the bus meanwhile, and a recorder that does not run
        QVERIFY(!BarState::records({u":1.200/StatusNotifierItem"_s}, 90, pidOf));
        QVERIFY(!BarState::records({u":1.200/StatusNotifierItem"_s}, 0, pidOf));
    }
};

QTEST_GUILESS_MAIN(TestBarState)
#include "tst_barstate.moc"
