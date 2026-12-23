// The temperatures the game bar shows, from the kernel's sensors.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

namespace GameStats
{
// what is not known stays below zero
struct Reading {
    int cpuTemp = -1;
    int gpuTemp = -1;
};

// The processor and the graphics card, from <root>/class/hwmon.
Reading readSensors(const QString &root = QStringLiteral("/sys"));
}
