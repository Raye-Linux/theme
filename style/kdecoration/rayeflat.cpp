/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "rayeflat.h"

#include "../../looks/lookfile.h"

#include <QPainterPath>

#include <cmath>

namespace Raye
{
namespace Flat
{
namespace
{
qreal luminance(const QColor &color)
{
    const auto part = [](qreal v) {
        return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * part(color.redF()) + 0.7152 * part(color.greenF()) + 0.0722 * part(color.blueF());
}

QColor named(const QJsonObject &data, const char *key)
{
    const QString text = data.value(QLatin1String(key)).toString();
    return text.isEmpty() ? QColor() : QColor::fromString(text);
}
}

Frame read(const QString &look, bool accentChosen)
{
    // Glass and Retro draw a frame of their own
    const QString base = RayeLook::base(look);
    if (base == QLatin1String("windows7") || base == QLatin1String("retro")) {
        return {};
    }
    const QJsonObject values = RayeLook::read(look).value(QLatin1String("values")).toObject();
    const QJsonObject data = values.value(QLatin1String("frame")).toObject();
    Frame frame;
    frame.width = qBound(0, data.value(QLatin1String("width")).toInt(), 16);
    if (!frame.isValid()) {
        return {};
    }
    frame.titleHeight = qBound(24, data.value(QLatin1String("titleHeight")).toInt(frame.titleHeight), 48);
    frame.centered = data.value(QLatin1String("centered")).toBool();
    frame.closeFilled = data.value(QLatin1String("closeFilled")).toBool();
    frame.accent = accentChosen ? QColor() : named(values, "accent");
    frame.restDay = named(data, "restDay");
    frame.restNight = named(data, "restNight");
    return frame;
}

QColor color(const Frame &frame, bool dark, bool active, const QColor &accent)
{
    if (!active) {
        const QColor rest(dark ? frame.restNight : frame.restDay);
        return rest.isValid() ? rest : dark ? QColor(0x3A, 0x3A, 0x40) : QColor(0xD6, 0xD6, 0xDB);
    }
    // the look's own accent, while the scheme still has Raye's
    return frame.accent.isValid() && accent.rgb() == qRgb(0x7B, 0x3C, 0xFF) ? frame.accent : QColor(accent.rgb());
}

QColor ink(const QColor &on)
{
    const QColor dark(0x17, 0x15, 0x1C);
    const qreal under(luminance(on) + 0.05);
    return 1.05 / under >= under / (luminance(dark) + 0.05) ? QColor(Qt::white) : dark;
}

void paint(QPainter *painter, const QRectF &frame, const QRectF &client, const QColor &color)
{
    QPainterPath path;
    path.setFillRule(Qt::OddEvenFill);
    path.addRect(frame);
    if (!client.isEmpty()) {
        path.addRect(client);
    }
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, false);
    painter->fillPath(path, color);
    painter->restore();
}
}
}
