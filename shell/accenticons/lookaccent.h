/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QByteArray>
#include <QColor>
#include <QString>

namespace Raye::Icons
{
//* "accent" of a look.json; invalid when the look brings none
QColor accentOfLook(const QByteArray &data);

//* the folder of a look, or nothing for a name that is not one
QString lookFile(const QString &look);

//* the rule of Tokens.qml: the look's accent, until the person chooses one
QColor accentInUse(const QColor &picked, bool chosen, const QColor &look);
}
