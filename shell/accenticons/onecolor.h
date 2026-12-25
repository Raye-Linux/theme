/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QByteArray>
#include <QColor>
#include <QHash>
#include <QImage>
#include <QList>
#include <QStringList>

#include <vector>

namespace Raye::Icons
{
struct Paint {
    QColor line;
    QColor ink;
};
//* the paint of an accent for night (white signs) or day (dark signs): a line
//* that would be lost on the taskbar is made lighter or darker
Paint paintFor(const QColor &accent, bool night);

//* An app's icon as one colour: its outline in the accent, the sign in it
//* white (dark in light mode). A picture of its own shape keeps its shades
//* as grays. Drawn for each size, so the lines stay a whole line when small.
class OneColor
{
public:
    explicit OneColor(const QImage &source);

    //* false: this icon would become an empty tile or a blob, it stays as it is
    bool usable() const { return m_usable; }
    //* a plain tile or disc with a sign on it
    bool tile() const { return m_tile; }
    //* One picture for each paint, twice `size` in pixels for sharp screens;
    //* none when the icon is not usable.
    QList<QImage> draw(int size, const QList<Paint> &paints, bool thick = false) const;

private:
    bool m_usable = false;
    bool m_tile = false;
    bool m_plain = false; // one shade all over
    int m_width = 0;
    int m_height = 0;
    std::vector<float> m_shape; // how much of each pixel is the icon
    std::vector<float> m_tone; // how much ink it takes
    std::vector<float> m_depth; // steps to the edge, with room around: inside is above 0
};

//* The apps of the PC by icon name, with the picture each shows today.
struct AppPicture {
    QString name;
    QString file;
};
//* `home`: ~/.local/share; `system`: the other folders with applications/ and
//* icons/, the first wins. Raye's own drawings are never read in `home`,
//* where the ones made here are.
QList<AppPicture> appPictures(const QString &home, const QStringList &system);

//* the picture for a line of AppPicture, at least as large as it is read; null when it is none
QImage readPicture(const QString &file);
//* an .svg already read, `size` pixels wide and high; null when it is none
QImage readSvg(const QByteArray &svg, int size);
//* an .svg around a drawing: Raye's themes hold no other kind
QByteArray svgAround(const QImage &image, int size);
}
