/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "rayeretro.h"

#include <QLinearGradient>
#include <QPainter>

namespace Raye
{
namespace Retro
{
Spec specFor(bool dark, bool active)
{
    if (dark) {
        return active ? Spec{{{0.0, 0xff5b8ae0}, {0.08, 0xff3565bd}, {0.35, 0xff234c99}, {0.85, 0xff2a57ab}, {1.0, 0xff183873}},
                             QColor(0x21, 0x4a, 0x96), QColor(0x0b, 0x1c, 0x40), QColor(Qt::white), QColor(0x06, 0x12, 0x2c)}
                      : Spec{{{0.0, 0xff566480}, {0.08, 0xff434f69}, {0.35, 0xff364159}, {0.85, 0xff3b4761}, {1.0, 0xff2a344a}},
                             QColor(0x33, 0x3e, 0x56), QColor(0x14, 0x1a, 0x28), QColor(0xc3, 0xcb, 0xdb), QColor(0x14, 0x1a, 0x28)};
    }
    return active ? Spec{{{0.0, 0xff6ea6fb}, {0.08, 0xff3a7bee}, {0.35, 0xff1f5cd8}, {0.85, 0xff2c6eea}, {1.0, 0xff1746b4}},
                         QColor(0x1f, 0x59, 0xd2), QColor(0x0d, 0x2f, 0x86), QColor(Qt::white), QColor(0x0b, 0x28, 0x70)}
                  : Spec{{{0.0, 0xffb3c6f1}, {0.08, 0xff96aee6}, {0.35, 0xff839edd}, {0.85, 0xff8ca6e3}, {1.0, 0xff7189c6}},
                         QColor(0x86, 0x9f, 0xdc), QColor(0x5d, 0x75, 0xb0), QColor(0xf0, 0xf4, 0xff), QColor(0x5d, 0x75, 0xb0)};
}

QPainterPath frameShape(const QRectF &frame, qreal topLeft, qreal topRight)
{
    QPainterPath path;
    path.moveTo(frame.bottomLeft());
    path.lineTo(frame.left(), frame.top() + topLeft);
    if (topLeft > 0) {
        path.arcTo(QRectF(frame.left(), frame.top(), 2 * topLeft, 2 * topLeft), 180, -90);
    }
    path.lineTo(frame.right() - topRight, frame.top());
    if (topRight > 0) {
        path.arcTo(QRectF(frame.right() - 2 * topRight, frame.top(), 2 * topRight, 2 * topRight), 90, -90);
    }
    path.lineTo(frame.bottomRight());
    path.closeSubpath();
    return path;
}

void paintFrame(QPainter *painter, const QRectF &frame, const QRectF &client, qreal titleHeight, qreal topLeft, qreal topRight, const Spec &spec, qreal hairline)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(Qt::NoPen);
    if (!client.isEmpty()) {
        QPainterPath around;
        around.addRect(frame);
        around.addRect(client);
        painter->setClipPath(around, Qt::IntersectClip);
    }
    const QRectF inside(frame.adjusted(hairline, hairline, -hairline, -hairline));
    const QPainterPath outer(frameShape(frame, topLeft, topRight));
    const QPainterPath inner(frameShape(inside, std::max(0.0, topLeft - hairline), std::max(0.0, topRight - hairline)));
    painter->fillPath(outer, spec.edge);
    painter->fillPath(inner, spec.frame);
    if (titleHeight > 0) {
        QLinearGradient light(0, inside.top(), 0, frame.top() + titleHeight);
        light.setStops(spec.title);
        painter->setClipRect(QRectF(frame.left(), frame.top(), frame.width(), titleHeight), Qt::IntersectClip);
        painter->fillPath(inner, light);
    }
    painter->restore();
}

void paintButton(QPainter *painter, const QRectF &button, qreal unit, bool close, bool hovered, bool pressed, bool active, bool enabled, bool dark,
                 const QColor &closeColor)
{
    QColor base(close ? (closeColor.isValid() ? closeColor : QColor(0xd9, 0x4a, 0x2b)) : QColor(0x34, 0x6f, 0xe4));
    if (dark) {
        base = base.darker(125);
    }
    if (pressed) {
        base = base.darker(130);
    } else if (hovered) {
        base = base.lighter(118);
    }
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setOpacity(painter->opacity() * (!enabled ? 0.45 : active || hovered || pressed ? 1.0 : 0.65));
    const QRectF face(button.adjusted(0.5, 0.5, -0.5, -0.5));
    QLinearGradient light(face.topLeft(), face.bottomRight());
    light.setColorAt(0.0, pressed ? base.darker(115) : base.lighter(155));
    light.setColorAt(0.45, base);
    light.setColorAt(1.0, pressed ? base.lighter(115) : base.darker(125));
    painter->setBrush(light);
    painter->setPen(QPen(QColor(255, 255, 255, dark ? 170 : 235), 1));
    painter->drawRoundedRect(face, ButtonRadius * unit, ButtonRadius * unit);
    painter->restore();
}
}
}
