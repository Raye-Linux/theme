/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

// The glass window frame of the Windows 7 look, as plain functions the
// decoration and its tests share. Glass is a tint over what KWin blurs
// behind the frame, with a diagonal sheen; the plain version is the same
// frame in solid colours, for when the transparency effects are off or the
// PC cannot blur. Every colour and shape here is Raye's own. All sizes are
// logical pixels at 100 %.

#include <QColor>
#include <QPainterPath>
#include <QRectF>

class QPainter;

namespace Raye
{
namespace Glass
{
//* the frame around the window: sides and bottom
constexpr int FrameWidth = 8;
constexpr int TitleBarHeight = 30;
constexpr int CornerRadius = 8;

struct Spec {
    //* the fill of the frame; translucent in glass, opaque in plain
    QColor tint;
    //* the brightest point of the diagonal sheen; invalid in plain
    QColor sheen;
    //* 1 px light line inside the outer edge and around the window
    QColor innerEdge;
    //* 1 px dark line at the outer edge and around the window
    QColor outerEdge;
    bool translucent = false;
};

//* the frame colours; the accent colours the tint a little
Spec specFor(bool dark, bool active, bool plain, const QColor &accent);

//* the frame without the window: what the tint fills and what KWin blurs
QPainterPath frameShape(const QRectF &frame, const QRectF &client, qreal radius);

//* paints the frame; `client` is left untouched
void paintFrame(QPainter *painter, const QRectF &frame, const QRectF &client, qreal radius, const Spec &spec);

//* the title: dark ink on a light glow by day, light ink on a dark glow by night
QColor captionColor(bool dark);
QColor captionGlow(bool dark);
}
}
