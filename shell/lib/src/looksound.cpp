// SPDX-License-Identifier: GPL-3.0-or-later
#include "looksound.h"

#include <KConfigGroup>

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

namespace
{
const QString defaultSet = u"raye"_s;

QString dataFile(const QString &path)
{
    return QStandardPaths::locate(QStandardPaths::GenericDataLocation, path);
}
}

QString LookSound::setOf(const QString &look)
{
    QFile file(dataFile(u"raye/looks/%1/look.json"_s.arg(look)));
    if (!file.open(QIODevice::ReadOnly))
        return defaultSet;
    const QString id = QJsonDocument::fromJson(file.readAll()).object().value(u"sounds"_s).toString();
    static const QRegularExpression word(u"^[a-z0-9-]{1,40}$"_s);
    if (!word.match(id).hasMatch() || dataFile(u"sounds/%1/index.theme"_s.arg(id)).isEmpty())
        return defaultSet;
    return id;
}

void LookSound::follow(const QString &look, const KSharedConfigPtr &globals)
{
    globals->reparseConfiguration();
    KConfigGroup sounds = globals->group(u"Sounds"_s);
    const QString current = sounds.readEntry("Theme", defaultSet);
    if (sounds.readEntry("ThemeChosen", false) || (current != defaultSet && !current.startsWith(u"raye-"_s)))
        return;
    const QString wanted = setOf(look);
    if (wanted == current)
        return;
    sounds.writeEntry("Theme", wanted, KConfig::Notify);
    globals->sync();
}
