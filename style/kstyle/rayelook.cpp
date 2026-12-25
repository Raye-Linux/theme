/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "rayelook.h"

#include "rayetokens.h"

#include "../../looks/lookfile.h"

#include <QJsonArray>
#include <QJsonObject>

namespace Raye
{
namespace Look
{
namespace
{
QJsonObject s_day;
QJsonObject s_night;

QJsonObject merged(QJsonObject values, const QJsonObject &over)
{
    for (auto it = over.begin(); it != over.end(); ++it) {
        values.insert(it.key(), it.value());
    }
    return values;
}

QJsonValue value(const char *name, const QPalette &palette)
{
    return (Tokens::isDark(palette) ? s_night : s_day).value(QLatin1String(name));
}
}

QString normalize(const QString &value)
{
    return RayeLook::normalize(value);
}

QString base(const QString &look)
{
    return RayeLook::base(look);
}

void choose(const QString &look, bool accentChosen)
{
    s_day = s_night = QJsonObject();
    const QString id = normalize(look);
    if (id == QLatin1String("windows11")) {
        return;
    }
    const QJsonObject data = RayeLook::read(id);
    if (data.isEmpty()) {
        return;
    }
    QJsonObject values = data.value(QLatin1String("values")).toObject();
    if (accentChosen) {
        values.remove(QLatin1String("accent"));
    }
    s_day = merged(values, data.value(QLatin1String("day")).toObject());
    s_night = merged(values, data.value(QLatin1String("night")).toObject());
}

bool active()
{
    return !s_day.isEmpty();
}

qreal number(const char *name, qreal fallback)
{
    return s_day.value(QLatin1String(name)).toDouble(fallback);
}

QColor color(const char *name, const QPalette &palette, const QColor &fallback)
{
    if (!active()) {
        return fallback;
    }
    const QString text = value(name, palette).toString();
    return text.isEmpty() ? fallback : QColor(text);
}

Face face(const char *name, const QPalette &palette)
{
    Face face;
    if (!active()) {
        return face;
    }
    const QJsonObject data = value(name, palette).toObject();
    const QJsonArray stops = data.value(QLatin1String("stops")).toArray();
    if (stops.size() != 4) {
        return face;
    }
    for (int i = 0; i < 4; ++i) {
        face.stops[i] = QColor(stops.at(i).toString());
    }
    face.border = QColor(data.value(QLatin1String("border")).toString());
    face.light = QColor(data.value(QLatin1String("light")).toString());
    face.text = QColor(data.value(QLatin1String("text")).toString());
    return face;
}

Shapes &shapes()
{
    static Shapes s_shapes;
    return s_shapes;
}

Shapes checked(Shapes shapes)
{
    if (shapes.corners < 0 || shapes.corners > 200) {
        shapes.corners = -1;
    }
    if (shapes.opacity < 30 || shapes.opacity > 100) {
        shapes.opacity = -1;
    }
    if (shapes.density != QLatin1String("compact") && shapes.density != QLatin1String("roomy")) {
        shapes.density.clear();
    }
    return shapes;
}

int rounded(int standard, qreal look)
{
    return shapes().corners < 0 ? qRound(look) : qRound(standard * shapes().corners / 100.0);
}

int sized(qreal look, int compact, int roomy)
{
    const QString &density = shapes().density;
    return density.isEmpty() ? qRound(look) : density == QLatin1String("compact") ? qMin(qRound(look), compact) : qMax(qRound(look), roomy);
}

static QLinearGradient gradientOf(const QRectF &rect, const Face &face)
{
    QLinearGradient gradient(rect.topLeft(), rect.bottomLeft());
    gradient.setColorAt(0, face.stops[0]);
    gradient.setColorAt(0.49, face.stops[1]);
    gradient.setColorAt(0.5, face.stops[2]);
    gradient.setColorAt(1, face.stops[3]);
    return gradient;
}

void paintBar(QPainter *painter, const QRectF &rect, const Face &face)
{
    painter->fillRect(rect, gradientOf(rect, face));
    painter->fillRect(QRectF(rect.left(), rect.top(), rect.width(), 1), face.light);
    painter->fillRect(QRectF(rect.left(), rect.bottom() - 1, rect.width(), 1), face.border);
}

void paintFace(QPainter *painter, const QRectF &rect, const Face &face, qreal radius)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setBrush(gradientOf(rect, face));
    painter->setPen(face.border);
    painter->drawRoundedRect(rect.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
    painter->setBrush(Qt::NoBrush);
    painter->setPen(face.light);
    painter->drawRoundedRect(rect.adjusted(1.5, 1.5, -1.5, -1.5), qMax(0.0, radius - 1), qMax(0.0, radius - 1));
    painter->restore();
}
}
}
