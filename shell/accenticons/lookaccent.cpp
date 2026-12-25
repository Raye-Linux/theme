/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "lookaccent.h"
#include "recolour.h"

#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>

namespace Raye::Icons
{
QColor accentOfLook(const QByteArray &data)
{
    const QJsonObject values = QJsonDocument::fromJson(data).object().value(QLatin1String("values")).toObject();
    return QColor(values.value(QLatin1String("accent")).toString());
}

QString lookFile(const QString &look)
{
    const bool plain = !look.isEmpty() && std::all_of(look.cbegin(), look.cend(), [](QChar c) {
        return (c >= u'a' && c <= u'z') || (c >= u'0' && c <= u'9') || c == u'-';
    });
    return plain ? QStringLiteral("raye/looks/%1/look.json").arg(look) : QString();
}

QColor accentInUse(const QColor &picked, bool chosen, const QColor &look)
{
    const bool shipped = !picked.isValid() || picked.rgb() == shippedAccent.rgb();
    return shipped && !chosen && look.isValid() ? look : picked;
}
}
