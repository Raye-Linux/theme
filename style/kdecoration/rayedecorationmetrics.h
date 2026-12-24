/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

// Sizes and colours of the Raye window frame (theming spec 1.10, 3.3,
// 3.12), as plain functions the decoration and its tests share. All sizes
// are logical pixels at 100 %; KWin scales them.

#include <QColor>
#include <QPainterPath>
#include <QRectF>
#include <QString>

namespace Raye
{
namespace DecorationMetrics
{
constexpr int TitleBarHeight = 32;
constexpr int ButtonWidth = 46;
constexpr int ButtonHeight = 32;
constexpr int CornerRadius = 8;
constexpr int IconSize = 16;
//* the icon sits 12 px from the left edge, the title 12 px after it
constexpr int IconMargin = 12;
constexpr int GlyphSize = 10;
//* hovering Maximize this long opens Snap layouts
constexpr int SnapLayoutsDelayMs = 500;

//* the Snap layouts service of the shell, called if it runs
constexpr const char *SnapService = "org.raye.Snap";
constexpr const char *SnapPath = "/Snap";
constexpr const char *SnapInterface = "org.raye.Snap";
constexpr const char *SnapMethod = "showLayouts";

struct Corners {
    qreal topLeft = 0;
    qreal topRight = 0;
    qreal bottomRight = 0;
    qreal bottomLeft = 0;
};

//* the look [Appearance] Look of rayeshellrc names: "windows10", "win10" or
//* "10"; "windows7", "win7" or "7"; "retro"; anything else is the Windows 11 look
enum class Look { Windows11, Windows10, Windows7, Retro };
Look lookFor(const QString &value);

//* [Appearance] Look of rayeshellrc names the Windows 10 look ("windows10",
//* "win10" or "10"); anything else is the Windows 11 look
bool isWindows10Look(const QString &value);

//* window corners: 8 px, square in the Windows 10 look
qreal cornerRadiusFor(bool windows10);

//* the same with the corners the person chose (% of 8 px, -1 for none). The glass
//* frame of the Windows 7 look is drawn for its own corners and keeps them.
qreal cornerRadiusFor(Look look, int ownCorners);

//* corner radii: square on any side that touches a screen edge, and when maximized
Corners cornersFor(qreal radius, bool maximized, Qt::Edges adjacentScreenEdges);

//* the glyph area centred in a caption button, on the device pixel grid
QRectF glyphRect(const QRectF &buttonRect, qreal scale, qreal size = GlyphSize);

//* the outline of the close cross in \a glyph, to be filled: Qt draws a thin
//* diagonal line half a pixel off, which leaves the cross grey and crooked
QPainterPath closeCross(const QRectF &glyph, qreal stroke);

//* the round caption buttons: a disc in a narrower button; and the coloured dots
constexpr int RoundButtonWidth = 34;
constexpr int RoundButtonDisc = 26;
constexpr int DotButtonWidth = 24;
constexpr int DotButtonDisc = 14;
//* kept free between them and the side of the window
constexpr int LooseButtonsMargin = 6;

//* how the caption buttons are drawn, whatever the look
enum class Family { Wide, Round, Dots, Glass, Retro };
struct ButtonSizes {
    qreal minimize = ButtonWidth;
    qreal other = ButtonWidth;
    qreal close = ButtonWidth;
    //* 0: as tall as the title bar
    qreal height = 0;
    //* round buttons and dots only
    qreal disc = 0;
    //* the sign, 10 being its own size
    qreal sign = GlyphSize;
};
//* the sizes of [Windeco] ButtonWidth, ButtonHeight, SignSize and WideClose; 0 is
//* the family's own. The height of a round button or a dot is its disc.
ButtonSizes buttonSizes(Family family, int width, int height, int sign, bool wideClose);

enum class Dot { Close, Minimize, Maximize, Other };
//* a dot: its colour, grey while the window is not the one in use
QColor dotColor(Dot dot, bool active, bool pressed, bool dark, const QColor &close = QColor());
//* the sign on a dot, dark on the colours
QColor dotGlyph(Dot dot);

//* the disc of a round button, always there, stronger under the pointer
QColor roundButtonBackground(bool close, bool hovered, bool pressed, const QColor &titleBar, bool dark, const QColor &closeColor = QColor());

//* the colour of [Windeco] OutlineColor or CloseColor, "#rrggbb"; invalid for anything else
QColor chosenColor(const QString &value);

//* backplate of a caption button; invalid when nothing is drawn
QColor buttonBackground(bool close, bool hovered, bool pressed, const QColor &titleBar, bool dark, const QColor &closeColor = QColor());

//* glyph colour on the close button: white on its red, dark on a light chosen colour
QColor closeGlyph(const QColor &closeColor = QColor());

//* 1 px window outline: stroke.surface over the title bar, or the accent with the accent
//* border on. Always opaque: KWin adds a translucent outline at full strength.
QColor outlineColor(const QColor &titleBar, bool dark, const QColor &text, const QColor &accent, bool accentBorder);

struct Shadow {
    qreal radius = 0;
    qreal offsetY = 0;
    qreal opacity = 0;
};

//* window shadow, from inactive (0) to active (1); strength 0..1 scales the opacity
Shadow shadowFor(bool dark, qreal activeness, qreal strength);
}
}
