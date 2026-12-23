/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "rayedecorationmetrics.h"

#include <QPainterPathStroker>
#include <QtMath>

namespace Raye
{
namespace DecorationMetrics
{
namespace
{
qreal lerp(qreal from, qreal to, qreal t)
{
    return from + (to - from) * t;
}

qreal snap(qreal value, qreal scale)
{
    return scale > 0 ? qRound(value * scale) / scale : value;
}

QColor over(const QColor &base, const QColor &top, qreal alpha)
{
    return QColor::fromRgbF(base.redF() + (top.redF() - base.redF()) * alpha,
                            base.greenF() + (top.greenF() - base.greenF()) * alpha,
                            base.blueF() + (top.blueF() - base.blueF()) * alpha)
        .toRgb();
}

const QColor closeRed(0xE5, 0x33, 0x4F);
const QColor closeRedPressed(0xC2, 0x2A, 0x44);
const QColor dayInk(0x1A, 0x10, 0x28);
}

Look lookFor(const QString &value)
{
    const QString v = value.trimmed().toLower();
    if (v == QLatin1String("windows10") || v == QLatin1String("win10") || v == QLatin1String("10")) {
        return Look::Windows10;
    }
    if (v == QLatin1String("windows7") || v == QLatin1String("win7") || v == QLatin1String("7")) {
        return Look::Windows7;
    }
    return Look::Windows11;
}

bool isWindows10Look(const QString &value)
{
    return lookFor(value) == Look::Windows10;
}

qreal cornerRadiusFor(bool windows10)
{
    return windows10 ? 0 : CornerRadius;
}

Corners cornersFor(qreal radius, bool maximized, Qt::Edges edges)
{
    Corners corners;
    if (maximized) {
        return corners;
    }
    const bool left(edges & Qt::LeftEdge);
    const bool right(edges & Qt::RightEdge);
    const bool top(edges & Qt::TopEdge);
    const bool bottom(edges & Qt::BottomEdge);
    corners.topLeft = (left || top) ? 0 : radius;
    corners.topRight = (right || top) ? 0 : radius;
    corners.bottomRight = (right || bottom) ? 0 : radius;
    corners.bottomLeft = (left || bottom) ? 0 : radius;
    return corners;
}

QRectF glyphRect(const QRectF &buttonRect, qreal scale)
{
    const QPointF centre(buttonRect.center());
    const qreal half(GlyphSize / 2.0);
    return QRectF(snap(centre.x() - half, scale), snap(centre.y() - half, scale), GlyphSize, GlyphSize);
}

QPainterPath closeCross(const QRectF &glyph, qreal stroke)
{
    const QRectF ends(glyph.adjusted(stroke / 2, stroke / 2, -stroke / 2, -stroke / 2));
    QPainterPath lines;
    lines.moveTo(ends.topLeft());
    lines.lineTo(ends.bottomRight());
    lines.moveTo(ends.topRight());
    lines.lineTo(ends.bottomLeft());
    QPainterPathStroker stroker;
    stroker.setWidth(stroke);
    stroker.setCapStyle(Qt::RoundCap);
    QPainterPath outline(stroker.createStroke(lines));
    outline.setFillRule(Qt::WindingFill);
    return outline;
}

QColor buttonBackground(bool close, bool hovered, bool pressed, const QColor &titleBar, bool dark)
{
    if (!hovered && !pressed) {
        return QColor();
    }
    if (close) {
        return pressed ? closeRedPressed : closeRed;
    }
    // fill.subtle.hover / pressed: white at 6 / 4 % on night, the dark ink at 4 / 2.5 % on day
    const QColor ink(dark ? QColor(Qt::white) : dayInk);
    const qreal alpha(pressed ? (dark ? 0.04 : 0.025) : (dark ? 0.06 : 0.04));
    return over(titleBar, ink, alpha);
}

QColor dotColor(Dot dot, bool active, bool pressed, bool dark)
{
    QColor color(dark ? QColor(0x5C, 0x59, 0x66) : QColor(0xC4, 0xC1, 0xCC));
    if (active) {
        switch (dot) {
        case Dot::Close:
            color = QColor(0xE5, 0x48, 0x4D);
            break;
        case Dot::Minimize:
            color = QColor(0xE8, 0xA3, 0x17);
            break;
        case Dot::Maximize:
            color = QColor(0x3D, 0xA8, 0x6B);
            break;
        case Dot::Other:
            break;
        }
    }
    return pressed ? color.darker(125) : color;
}

QColor dotGlyph(Dot dot)
{
    return dot == Dot::Other ? QColor(Qt::white) : QColor(0x14, 0x0C, 0x1E);
}

QColor roundButtonBackground(bool close, bool hovered, bool pressed, const QColor &titleBar, bool dark)
{
    if (close && (hovered || pressed)) {
        return pressed ? closeRedPressed : closeRed;
    }
    const qreal alpha(pressed ? 0.20 : hovered ? 0.15 : 0.08);
    return over(titleBar, dark ? QColor(Qt::white) : dayInk, alpha);
}

QColor chosenOutline(const QString &value)
{
    // "#rrggbb" only: a name or a translucent colour is not what Settings writes
    return value.size() == 7 && value.startsWith(QLatin1Char('#')) ? QColor::fromString(value) : QColor();
}

QColor closeGlyphOnRed()
{
    return Qt::white;
}

QColor outlineColor(const QColor &titleBar, bool dark, const QColor &text, const QColor &accent, bool accentBorder)
{
    if (accentBorder) {
        return QColor(accent.rgb());
    }
    const QColor stroke(dark ? QColor(Qt::white) : text);
    const qreal share = dark ? 0.09 : 0.10;
    const auto mix = [share](int under, int over) {
        return qRound(under + (over - under) * share);
    };
    return QColor(mix(titleBar.red(), stroke.red()), mix(titleBar.green(), stroke.green()), mix(titleBar.blue(), stroke.blue()));
}

Shadow shadowFor(bool dark, qreal activeness, qreal strength)
{
    activeness = qBound(0.0, activeness, 1.0);
    strength = qBound(0.0, strength, 1.0);
    // blur radius / y offset / opacity of the shadow colour (theming spec 3.3)
    const Shadow active = dark ? Shadow{56, 18, 0.50} : Shadow{40, 16, 0.22};
    const Shadow inactive = dark ? Shadow{28, 8, 0.30} : Shadow{22, 6, 0.14};
    Shadow shadow;
    shadow.radius = lerp(inactive.radius, active.radius, activeness);
    shadow.offsetY = lerp(inactive.offsetY, active.offsetY, activeness);
    shadow.opacity = lerp(inactive.opacity, active.opacity, activeness) * strength;
    return shadow;
}
}
}
