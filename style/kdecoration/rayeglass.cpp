/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "rayeglass.h"

#include <QLinearGradient>
#include <QPainter>
#include <algorithm>
#include <cmath>

namespace Raye
{
namespace Glass
{
namespace
{
// the glass before the accent: a blue grey by day, a deep blue by night
const QColor dayGlass(0x76, 0xA0, 0xD6);
const QColor nightGlass(0x1B, 0x2B, 0x45);
// what the plain frame sits on, so it keeps the colour glass has over a pale wallpaper
const QColor dayBase(0xE4, 0xEC, 0xF6);
const QColor nightBase(0x2B, 0x31, 0x3C);
const QColor edgeInk(0x08, 0x14, 0x2C);

constexpr qreal AccentShare = 0.25;
constexpr qreal ActiveAlpha = 0.46;
constexpr qreal InactiveAlpha = 0.30;
constexpr qreal NightExtraAlpha = 0.12;
constexpr qreal SheenAlpha = 0.34;
// the sheen runs across the frame at this slope: two bright bands
constexpr qreal SheenSlope = 0.45;

QColor mix(const QColor &a, const QColor &b, qreal share)
{
    const qreal keep = 1.0 - share;
    return QColor::fromRgbF(a.redF() * keep + b.redF() * share, a.greenF() * keep + b.greenF() * share, a.blueF() * keep + b.blueF() * share);
}

QColor withAlpha(QColor color, qreal alpha)
{
    color.setAlphaF(alpha);
    return color;
}

//* a line of `width` just inside `outer`
QPainterPath ring(const QRectF &outer, qreal width, qreal radius)
{
    QPainterPath path;
    path.setFillRule(Qt::OddEvenFill);
    const QRectF inner = outer.adjusted(width, width, -width, -width);
    if (radius > 0) {
        path.addRoundedRect(outer, radius, radius);
        path.addRoundedRect(inner, std::max<qreal>(0, radius - width), std::max<qreal>(0, radius - width));
    } else {
        path.addRect(outer);
        path.addRect(inner);
    }
    return path;
}

struct Face {
    QColor top;
    QColor upper;
    QColor lower;
    QColor bottom;
};
}

qreal hairline(qreal scale)
{
    return std::max<qreal>(1.0, std::floor(scale)) / std::max<qreal>(scale, 0.1);
}

Spec specFor(bool dark, bool active, bool plain, const QColor &accent)
{
    Spec spec;
    const QColor glass = accent.isValid() ? mix(dark ? nightGlass : dayGlass, accent, AccentShare) : (dark ? nightGlass : dayGlass);
    const qreal alpha = (active ? ActiveAlpha : InactiveAlpha) + (dark ? NightExtraAlpha : 0);

    spec.translucent = !plain;
    if (plain) {
        // the colour the glass would have over the base, solid
        spec.tint = mix(dark ? nightBase : dayBase, glass, alpha);
    } else {
        spec.tint = withAlpha(glass, alpha);
        spec.sheen = withAlpha(Qt::white, dark ? SheenAlpha / 2 : SheenAlpha);
    }
    spec.innerEdge = withAlpha(Qt::white, dark ? 0.28 : (active ? 0.62 : 0.45));
    spec.outerEdge = withAlpha(edgeInk, active ? 0.72 : 0.50);
    return spec;
}

QPainterPath frameShape(const QRectF &frame, const QRectF &client, qreal radius)
{
    QPainterPath shape;
    shape.setFillRule(Qt::OddEvenFill);
    shape.addRoundedRect(frame, radius, radius);
    if (client.isValid()) {
        shape.addRect(client);
    }
    return shape;
}

void paintFrame(QPainter *painter, const QRectF &frame, const QRectF &client, qreal radius, const Spec &spec, qreal scale, Qt::Edges edges)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    const QPainterPath shape = frameShape(frame, client, radius);

    painter->setPen(Qt::NoPen);
    painter->fillPath(shape, spec.tint);

    if (spec.translucent && spec.sheen.isValid()) {
        // two bright diagonal bands that fade to nothing, as light on a pane
        QLinearGradient sheen(frame.topLeft(), QPointF(frame.right(), frame.top() + frame.width() * SheenSlope));
        const QColor none = withAlpha(spec.sheen, 0);
        const QColor soft = withAlpha(spec.sheen, spec.sheen.alphaF() * 0.3);
        sheen.setColorAt(0.00, spec.sheen);
        sheen.setColorAt(0.28, soft);
        sheen.setColorAt(0.29, none);
        sheen.setColorAt(0.55, soft);
        sheen.setColorAt(0.56, none);
        sheen.setColorAt(1.00, none);
        painter->fillPath(shape, sheen);
    } else {
        // plain: one soft light from the top of the title bar, nothing else
        QLinearGradient light(frame.topLeft(), QPointF(frame.left(), frame.top() + TitleBarHeight));
        light.setColorAt(0, withAlpha(Qt::white, 0.22));
        light.setColorAt(1, withAlpha(Qt::white, 0));
        painter->fillPath(shape, light);
    }

    // Lines are filled rings on whole pixels. KWin paints the sides of a frame
    // turned by 90 degrees: a pen line lands on the pixel beside it there.
    const qreal line = hairline(scale);
    // no line along a screen edge: push that side out of the window
    const qreal away = 4 * line + radius;
    const QRectF outline = frame.adjusted(edges & Qt::LeftEdge ? 0 : -away, edges & Qt::TopEdge ? 0 : -away, edges & Qt::RightEdge ? 0 : away,
                                          edges & Qt::BottomEdge ? 0 : away);
    painter->setClipRect(frame, Qt::IntersectClip);
    // outer edge: a dark line, then a light one just inside it
    painter->fillPath(ring(outline, line, radius), spec.outerEdge);
    painter->fillPath(ring(outline.adjusted(line, line, -line, -line), line, std::max<qreal>(0, radius - line)), spec.innerEdge);

    // around the window: the light line, then the dark one against the window
    if (client.isValid()) {
        QRectF inside = client;
        if (inside.top() - frame.top() <= 2 * line) {
            // the edge lines are the top of the window: only the sides go on
            painter->setClipRect(frame.adjusted(0, 2 * line, 0, 0), Qt::IntersectClip);
            inside.setTop(frame.top() - away);
        }
        painter->fillPath(ring(inside.adjusted(-2 * line, -2 * line, 2 * line, 2 * line), line, 0), spec.innerEdge);
        painter->fillPath(ring(inside.adjusted(-line, -line, line, line), line, 0), spec.outerEdge);
    }
    painter->restore();
}

QPainterPath buttonsShape(const QRectF &buttons, qreal radius)
{
    const qreal r = std::min(radius, std::min(buttons.width(), buttons.height()) / 2);
    QPainterPath shape;
    shape.moveTo(buttons.topLeft());
    shape.lineTo(buttons.topRight());
    shape.lineTo(buttons.right(), buttons.bottom() - r);
    shape.arcTo(QRectF(buttons.right() - 2 * r, buttons.bottom() - 2 * r, 2 * r, 2 * r), 0, -90);
    shape.lineTo(buttons.left() + r, buttons.bottom());
    shape.arcTo(QRectF(buttons.left(), buttons.bottom() - 2 * r, 2 * r, 2 * r), 270, -90);
    shape.closeSubpath();
    return shape;
}

void paintButton(QPainter *painter, const QRectF &button, bool close, bool hovered, bool pressed, bool windowActive, bool plain, bool dark, const QColor &closeColor)
{
    // the face: a light upper half and a deeper lower half, as a glossy key.
    // Under the pointer it lights up from below, blue, or orange on Close
    Face face;
    if (close && closeColor.isValid() && (pressed || hovered || windowActive)) {
        const QColor base(pressed ? closeColor.darker(135) : hovered ? closeColor.lighter(115) : closeColor);
        const auto lit = [&base](qreal share) {
            const auto channel = [share](int value) { return qRound(value + (255 - value) * share); };
            return QColor(channel(base.red()), channel(base.green()), channel(base.blue()));
        };
        face = {lit(0.55), lit(0.25), base, lit(0.30)};
    } else if (close && pressed) {
        face = {QColor(0xC9, 0x8E, 0x80), QColor(0xA6, 0x48, 0x38), QColor(0x7C, 0x19, 0x0A), QColor(0xC0, 0x62, 0x3A)};
    } else if (close && hovered) {
        face = {QColor(0xFA, 0xC3, 0xB4), QColor(0xEB, 0x7A, 0x62), QColor(0xD4, 0x3C, 0x1C), QColor(0xFF, 0xB0, 0x68)};
    } else if (close && windowActive) {
        face = {QColor(0xF0, 0xA7, 0x9B), QColor(0xD6, 0x61, 0x4F), QColor(0xBB, 0x2E, 0x18), QColor(0xD9, 0x69, 0x4E)};
    } else if (pressed) {
        face = {QColor(0x86, 0xA6, 0xBE), QColor(0x42, 0x72, 0x98), QColor(0x15, 0x40, 0x64), QColor(0x30, 0x88, 0xB0)};
    } else if (hovered) {
        face = {QColor(0xBC, 0xDF, 0xF6), QColor(0x70, 0xB2, 0xDE), QColor(0x2A, 0x77, 0xB4), QColor(0x5E, 0xCC, 0xF2)};
    } else if (plain && dark) {
        face = {QColor(0x5A, 0x65, 0x78), QColor(0x42, 0x4C, 0x5E), QColor(0x2E, 0x37, 0x48), QColor(0x3A, 0x44, 0x56)};
    } else if (plain) {
        face = {QColor(Qt::white), QColor(0xE3, 0xEA, 0xF4), QColor(0xC9, 0xD4, 0xE4), QColor(0xDD, 0xE6, 0xF2)};
    } else {
        // over glass the face is mostly light, and fades with the window
        const qreal share = windowActive ? 1.0 : 0.45;
        face = {withAlpha(Qt::white, 0.53 * share), withAlpha(Qt::white, 0.20 * share), withAlpha(Qt::black, 0.11 * share), withAlpha(Qt::white, 0.18 * share)};
    }
    QLinearGradient fill(button.topLeft(), button.bottomLeft());
    fill.setColorAt(0.00, face.top);
    fill.setColorAt(0.48, face.upper);
    fill.setColorAt(0.50, face.lower);
    fill.setColorAt(1.00, face.bottom);
    painter->fillRect(button, fill);
}

void paintButtonLines(QPainter *painter, const QRectF &row, const QList<qreal> &separators, qreal radius, const Spec &spec, qreal scale)
{
    const qreal line = hairline(scale);
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setClipRect(row, Qt::IntersectClip);
    for (const qreal x : separators) {
        painter->fillRect(QRectF(x - line, row.top(), 3 * line, row.height() - line), withAlpha(Qt::white, spec.innerEdge.alphaF() * 0.6));
        painter->fillRect(QRectF(x, row.top(), line, row.height()), spec.outerEdge);
    }
    // the top of the row is the light line of the frame: these start above it
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(withAlpha(Qt::white, spec.innerEdge.alphaF() * 0.6), line));
    painter->drawPath(buttonsShape(row.adjusted(1.5 * line, -2 * line, -1.5 * line, -1.5 * line), std::max<qreal>(0, radius - line)));
    painter->setPen(QPen(spec.outerEdge, line));
    painter->drawPath(buttonsShape(row.adjusted(line / 2, -2 * line, -line / 2, -line / 2), radius));
    painter->restore();
}

QPainterPath signShape(Sign sign, const QRectF &button, qreal unit, qreal scale)
{
    const qreal grid = std::max<qreal>(scale, 0.1);
    const auto snap = [grid](qreal value) {
        return std::round(value * grid) / grid;
    };
    const qreal width = snap(11 * unit);
    const qreal height = snap(9 * unit);
    const qreal bold = snap(2 * unit);
    const QRectF box(snap(button.center().x() - width / 2), snap(button.center().y() - height / 2), width, height);

    QPainterPath shape;
    switch (sign) {
    case Sign::Minimize:
        shape.addRect(QRectF(box.left(), box.bottom() - snap(3 * unit), box.width(), snap(3 * unit)));
        break;
    case Sign::Maximize:
        shape = ring(box, bold, 0);
        break;
    case Sign::Restore: {
        // a window with a second one behind it, up and right
        const qreal step = snap(3 * unit);
        const QRectF front(box.left(), box.top() + step, box.width() - step, box.height() - step);
        const QRectF back(box.left() + step, box.top(), box.width() - step, box.height() - step);
        QPainterPath cover;
        cover.addRect(front.adjusted(0, -hairline(scale), hairline(scale), 0));
        shape = ring(back, bold, 0).subtracted(cover).united(ring(front, bold, 0));
        break;
    }
    case Sign::Close: {
        QPainterPath cross;
        cross.moveTo(box.topLeft());
        cross.lineTo(box.bottomRight());
        cross.moveTo(box.topRight());
        cross.lineTo(box.bottomLeft());
        QPainterPathStroker stroker;
        stroker.setWidth(2.6 * unit);
        stroker.setCapStyle(Qt::FlatCap);
        shape = stroker.createStroke(cross).simplified();
        break;
    }
    }
    return shape;
}

void paintSign(QPainter *painter, const QPainterPath &sign, const QColor &color, qreal scale)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    if (color.lightnessF() > 0.5) {
        painter->strokePath(sign, QPen(withAlpha(edgeInk, 0.62 * color.alphaF()), 2 * hairline(scale), Qt::SolidLine, Qt::SquareCap, Qt::RoundJoin));
    }
    painter->fillPath(sign, color);
    painter->restore();
}

QColor buttonGlyph(bool enabled, bool darkInk)
{
    return withAlpha(darkInk ? QColor(0x1B, 0x24, 0x30) : QColor(Qt::white), enabled ? 1.0 : 0.45);
}

QColor captionColor(bool dark)
{
    return dark ? QColor(0xF4, 0xF7, 0xFB) : QColor(0x0C, 0x14, 0x22);
}

QColor captionGlow(bool dark)
{
    return dark ? withAlpha(QColor(0x05, 0x0A, 0x14), 0.70) : withAlpha(Qt::white, 0.85);
}
}
}
