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
#include <QList>
#include <QPainterPath>
#include <QRectF>
#include <QSizeF>

class QPainter;

namespace Raye
{
namespace Glass
{
//* the frame around the window: sides and bottom
constexpr int FrameWidth = 8;
constexpr int TitleBarHeight = 30;
constexpr int CornerRadius = 8;
//* caption buttons hang under the two edge lines, joined, with round bottom corners
constexpr int MinimizeButtonWidth = 34;
constexpr int ButtonWidth = 32;
constexpr int CloseButtonWidth = 58;
constexpr int ButtonHeight = 18;

//* a button on whole pixels: no scale makes it taller or narrower than it is at 100 %
QSizeF buttonSize(int width, qreal unit, qreal scale);
constexpr int ButtonsRightMargin = 7;
constexpr int ButtonsRadius = 5;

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

//* one line of the frame in logical pixels: whole pixels of the screen
qreal hairline(qreal scale);

//* paints the frame; `client` is left untouched. `edges` are the sides that
//* touch no screen edge: only these get their lines
void paintFrame(QPainter *painter, const QRectF &frame, const QRectF &client, qreal radius, const Spec &spec, qreal scale = 1.0,
                Qt::Edges edges = Qt::TopEdge | Qt::LeftEdge | Qt::RightEdge | Qt::BottomEdge);

//* the outline of a row of caption buttons: square at the top, round at the bottom
QPainterPath buttonsShape(const QRectF &buttons, qreal radius);

//* one caption button: a glossy face, red for Close; brighter when hovered, darker when pressed
void paintButton(QPainter *painter, const QRectF &button, bool close, bool hovered, bool pressed, bool windowActive, bool plain, bool dark = false);

//* the lines of the row: dark around it and between the buttons, a light one inside
void paintButtonLines(QPainter *painter, const QRectF &row, const QList<qreal> &separators, qreal radius, const Spec &spec, qreal scale);

//* the bold signs of the row, centred on their button
enum class Sign { Minimize, Maximize, Restore, Close };
QPainterPath signShape(Sign sign, const QRectF &button, qreal unit, qreal scale);
//* the sign with a thin dark rim, so white reads on any glass
void paintSign(QPainter *painter, const QPainterPath &sign, const QColor &color, qreal scale);

//* the glyph on a caption button: white, or dark ink on the pale plain face of the day
QColor buttonGlyph(bool enabled, bool darkInk = false);

//* the title: dark ink on a light glow by day, light ink on a dark glow by night
QColor captionColor(bool dark);
QColor captionGlow(bool dark);
}
}
