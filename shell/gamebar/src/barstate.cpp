// SPDX-License-Identifier: GPL-3.0-or-later
#include "barstate.h"

#include <algorithm>

namespace BarState
{
QString counter(bool turnedOn, bool inSession)
{
    if (!turnedOn)
        return QStringLiteral("off");
    return inSession ? QStringLiteral("on") : QStringLiteral("signin");
}

bool records(const QStringList &items, qint64 pid, const std::function<qint64(const QString &)> &pidOf)
{
    return pid > 0 && std::any_of(items.cbegin(), items.cend(), [&](const QString &item) {
        return pidOf(item.section(QLatin1Char('/'), 0, 0)) == pid;
    });
}
}
