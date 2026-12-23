/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QByteArray>
#include <QColor>
#include <QImage>

namespace Raye::Icons
{
//* the colour every Raye icon is drawn in
inline const QColor shippedAccent(0x7B, 0x3C, 0xFF);

//* Turns the violets of Raye's icons into shades of one accent. A shade
//* keeps its distance in lightness, so gradients and white signs still read;
//* the accent's own lightness is kept in a range where they do.
class Recolour
{
public:
    explicit Recolour(const QColor &accent);

    //* the shade for a colour of the violet family; any other colour comes back as it is
    QColor shade(const QColor &color) const;

    //* the picture in the accent; empty when it has no violet of Raye's
    QByteArray svg(const QByteArray &source) const;
    QImage image(const QImage &source) const;

private:
    double m_lightness; // added to every shade
    double m_chroma; // times every shade's
    double m_hue; // the accent's, in degrees
};
}
