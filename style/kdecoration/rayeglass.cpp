/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "rayeglass.h"

#include <QLinearGradient>
#include <algorithm>
#include <QPainter>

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

void paintFrame(QPainter *painter, const QRectF &frame, const QRectF &client, qreal radius, const Spec &spec)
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

    // outer edge: a dark line, then a light one just inside it
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(spec.outerEdge, 1));
    painter->drawRoundedRect(frame.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
    painter->setPen(QPen(spec.innerEdge, 1));
    const qreal inner = std::max<qreal>(0, radius - 1);
    painter->drawRoundedRect(frame.adjusted(1.5, 1.5, -1.5, -1.5), inner, inner);

    // around the window: the light line, then the dark one against the window
    if (client.isValid()) {
        painter->setRenderHint(QPainter::Antialiasing, false);
        painter->setPen(QPen(spec.innerEdge, 1));
        painter->drawRect(client.adjusted(-2, -2, 1, 1));
        painter->setPen(QPen(spec.outerEdge, 1));
        painter->drawRect(client.adjusted(-1, -1, 0, 0));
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

void paintButton(QPainter *painter, const QRectF &button, bool close, bool hovered, bool pressed, bool windowActive, bool plain, bool dark)
{
    // the face: a light upper half and a deeper lower half, as a glossy key
    QColor top;
    QColor upper;
    QColor lower;
    QColor bottom;
    if (close && (windowActive || hovered || pressed)) {
        top = QColor(0xF0, 0xA7, 0x9B);
        upper = QColor(0xD6, 0x61, 0x4F);
        lower = QColor(0xBB, 0x2E, 0x18);
        bottom = QColor(0xD9, 0x69, 0x4E);
    } else if (plain && dark) {
        top = QColor(0x5A, 0x65, 0x78);
        upper = QColor(0x42, 0x4C, 0x5E);
        lower = QColor(0x2E, 0x37, 0x48);
        bottom = QColor(0x3A, 0x44, 0x56);
    } else {
        const qreal solid = plain ? 1.0 : 0.0;
        // over glass the face is mostly light; plain gives it a body
        top = withAlpha(QColor(0xFF, 0xFF, 0xFF), 0.53 + 0.47 * solid);
        upper = withAlpha(plain ? QColor(0xE3, 0xEA, 0xF4) : QColor(0xFF, 0xFF, 0xFF), 0.20 + 0.80 * solid);
        lower = withAlpha(plain ? QColor(0xC9, 0xD4, 0xE4) : QColor(0x00, 0x00, 0x00), 0.11 + 0.89 * solid);
        bottom = withAlpha(plain ? QColor(0xDD, 0xE6, 0xF2) : QColor(0xFF, 0xFF, 0xFF), 0.18 + 0.82 * solid);
    }
    QLinearGradient face(button.topLeft(), button.bottomLeft());
    face.setColorAt(0.00, top);
    face.setColorAt(0.48, upper);
    face.setColorAt(0.50, lower);
    face.setColorAt(1.00, bottom);
    painter->fillRect(button, face);

    if (pressed) {
        painter->fillRect(button, withAlpha(Qt::black, 0.22));
    } else if (hovered) {
        // a glow from the bottom, in the colour of the face
        QLinearGradient glow(button.topLeft(), button.bottomLeft());
        const QColor light = close ? QColor(0xFF, 0xD0, 0x90) : QColor(0x9A, 0xDC, 0xFF);
        glow.setColorAt(0.0, withAlpha(light, 0.10));
        glow.setColorAt(1.0, withAlpha(light, 0.75));
        painter->fillRect(button, glow);
    }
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
