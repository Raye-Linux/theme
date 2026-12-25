/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QColor>
#include <QImage>
#include <QString>

namespace Raye::Icons
{
//* How the person wants the icons, from Personalization > Icons.
struct Style {
    enum class Colors { Normal, Dark, One };
    enum class Outline { Off, Thin, Thick };
    enum class Line { Automatic, Accent, White, Black };

    Colors colors = Colors::Normal;
    Outline outline = Outline::Off;
    Line line = Line::Automatic;

    //* false: every icon is as it comes
    bool any() const { return colors != Colors::Normal || outline != Outline::Off; }
    //* for the note of the last drawing
    QString name() const;
};

//* The colour of the outline on the taskbar of the night or of the day:
//* automatic is light at night and dark by day. The accent is made lighter
//* or darker until it is seen.
QColor lineColor(Style::Line line, const QColor &accent, bool night);

//* each colour deeper, the light signs stay light
QImage darkened(const QImage &image);

//* the longer side of a picture while its line is worked out: a small icon needs less
int gridFor(int size);

//* The icon `size` large, in twice as many pixels for sharp screens, with a
//* line round it. It only gets smaller where the line would not fit.
QImage outlined(const QImage &source, int size, bool thick, const QColor &color);
}
