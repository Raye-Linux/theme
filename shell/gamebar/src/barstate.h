// What the bar says of the frame counter, and whether Raye's recorder is
// at work. No window, no bus: shared with the tests.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QStringList>

#include <functional>

namespace BarState
{
// The frame rate is shown in the game by MangoHud. The bar says whether
// it is there: "on", "off", or "signin" when the switch in Settings was
// turned on after this session began.
QString counter(bool turnedOn, bool inSession);

// The recorder shows an item in the tray while it records, and only then.
// items: what the tray lists ("service/path"); pid: the recorder's;
// pidOf: the process behind a service, 0 when it is gone.
bool records(const QStringList &items, qint64 pid, const std::function<qint64(const QString &)> &pidOf);
}
