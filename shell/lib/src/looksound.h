// SPDX-License-Identifier: GPL-3.0-or-later
// The sounds follow the look. Each look names its set in
// raye/looks/<look>/look.json ("sounds"); the default look has no file and
// its set is "raye". Run only when the look changes, never at sign-in.
#pragma once

#include <KSharedConfig>
#include <QString>

namespace LookSound
{
// the set of a look, "raye" if it names none or the named one is missing
QString setOf(const QString &look);
// writes [Sounds] Theme of kdeglobals for the look, unless the person chose
// a set ([Sounds] ThemeChosen) or uses one that is not Raye's
void follow(const QString &look, const KSharedConfigPtr &globals);
}
