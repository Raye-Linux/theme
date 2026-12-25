/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

// The flat window frame of a look that asks for one: "frame" in its file
// (looks/README.md). One colour all around, no line, no gloss.

#include <QColor>
#include <QPainter>
#include <QRectF>
#include <QString>

namespace Raye
{
namespace Flat
{
struct Frame {
    //* pixels at the sides and the bottom; 0: this look has no such frame
    int width = 0;
    int titleHeight = 32;
    //* the title in the middle of the window
    bool centered = false;
    //* Close stands on its red, not only under the pointer
    bool closeFilled = false;
    //* the accent the look brings, invalid when the person chose one
    QColor accent;
    QColor restDay;
    QColor restNight;
    bool isValid() const
    {
        return width > 0;
    }
    bool operator==(const Frame &) const = default;
};

//* what the file of a look says; no frame for the ones that say nothing
Frame read(const QString &look, bool accentChosen);

//* the colour of the frame: the accent of the window in use, grey for the others
QColor color(const Frame &frame, bool dark, bool active, const QColor &accent);

//* dark or light ink, the one that reads better on a colour
QColor ink(const QColor &on);

//* the frame without the window in it
void paint(QPainter *painter, const QRectF &frame, const QRectF &client, const QColor &color);
}
}
