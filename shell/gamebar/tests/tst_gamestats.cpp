// The temperatures of the game bar.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#include "gamestats.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace GameStats;

namespace
{
void put(const QString &path, const QByteArray &text)
{
    QDir().mkpath(path.section(QLatin1Char('/'), 0, -2));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(text);
}
}

class TestGameStats : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void theSensorsOfTheProcessorAndTheCard()
    {
        QTemporaryDir dir;
        const QString h = dir.path() + QStringLiteral("/class/hwmon/hwmon");
        put(h + QStringLiteral("0/name"), "nvme\n");
        put(h + QStringLiteral("0/temp1_input"), "39000\n");
        put(h + QStringLiteral("1/name"), "k10temp\n");
        put(h + QStringLiteral("1/temp1_input"), "61250\n");
        put(h + QStringLiteral("2/name"), "amdgpu\n");
        put(h + QStringLiteral("2/temp1_input"), "70000\n");
        const Reading r = readSensors(dir.path());
        QCOMPARE(r.cpuTemp, 61);
        QCOMPARE(r.gpuTemp, 70);
    }

    // a virtual PC has none: no invented number
    void withoutSensorsNothingIsKnown()
    {
        QTemporaryDir dir;
        const Reading r = readSensors(dir.path());
        QCOMPARE(r.cpuTemp, -1);
        QCOMPARE(r.gpuTemp, -1);
    }
};

QTEST_GUILESS_MAIN(TestGameStats)
#include "tst_gamestats.moc"
