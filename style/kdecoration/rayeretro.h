/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

// The window frame of the retro look: a strong blue title bar with round top
// corners, a thin frame of the same blue and three separate buttons. Drawn by
// Raye; no picture is loaded.
#pragma once

#include <QColor>
#include <QGradientStops>
#include <QPainterPath>
#include <QRectF>

class QPainter;

namespace Raye
{
namespace Retro
{
//* the frame around the window: sides and bottom
constexpr int FrameWidth = 4;
constexpr int TitleBarHeight = 30;
//* the square caption buttons, the room between them and to the side
constexpr int ButtonSize = 21;
constexpr int ButtonsSpacing = 2;
constexpr int ButtonsMargin = 5;
constexpr int ButtonRadius = 4;

struct Spec {
    //* the title bar from its top to its bottom
    QGradientStops title;
    QColor frame;
    //* 1 px at the outer edge
    QColor edge;
    QColor caption;
    QColor captionShadow;
};
Spec specFor(bool dark, bool active);

//* the outline of the window: round at the top, square at the bottom
QPainterPath frameShape(const QRectF &frame, qreal topLeft, qreal topRight);

//* the frame around `client`, which is left untouched, and the title bar over it
void paintFrame(QPainter *painter, const QRectF &frame, const QRectF &client, qreal titleHeight, qreal topLeft, qreal topRight, const Spec &spec, qreal hairline);

//* one caption button: blue, or red (or the chosen colour) for Close
void paintButton(QPainter *painter, const QRectF &button, qreal unit, bool close, bool hovered, bool pressed, bool active, bool enabled, bool dark,
                 const QColor &closeColor = QColor());
}
}
