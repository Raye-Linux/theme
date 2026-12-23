// SPDX-License-Identifier: GPL-3.0-or-later
#include "gamestats.h"

#include <QDir>
#include <QFile>

#include <algorithm>

namespace GameStats
{
namespace
{
QByteArray firstLine(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readLine().trimmed() : QByteArray();
}

// whole degrees, or -1: a sensor that is not there is written as 0
int degrees(double value)
{
    return value > 0 ? qRound(value) : -1;
}
}

Reading readSensors(const QString &root)
{
    static const QByteArrayList cpus{"coretemp", "k10temp", "zenpower", "cpu_thermal"};
    static const QByteArrayList gpus{"amdgpu", "nouveau", "radeon", "xe", "i915"};
    Reading reading;
    const QDir dir(root + QStringLiteral("/class/hwmon"));
    const QStringList entries = dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString &entry : entries) {
        const QString base = dir.filePath(entry);
        const QByteArray name = firstLine(base + QStringLiteral("/name"));
        int *slot = cpus.contains(name) ? &reading.cpuTemp : gpus.contains(name) ? &reading.gpuTemp : nullptr;
        if (!slot)
            continue;
        const int value = degrees(firstLine(base + QStringLiteral("/temp1_input")).toDouble() / 1000);
        // two cards: the one that works hardest
        *slot = std::max(*slot, value);
    }
    return reading;
}
}
