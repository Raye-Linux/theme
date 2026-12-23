/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

// What the look in use changes: raye/looks/<look>/look.json (see
// looks/README.md). The default look has no file: everything here then
// answers the fallback and nothing is read.

#include <QColor>
#include <QPainter>
#include <QPalette>
#include <QString>

namespace Raye
{
namespace Look
{
//* a glossy key: a light upper half over a deeper lower half
struct Face {
    QColor stops[4];
    QColor border;
    QColor light;
    QColor text;
    bool isValid() const
    {
        return border.isValid();
    }
};

//* the word a value of [Appearance] Look stands for
QString normalize(const QString &value);

//* reads the file of the look; an accent the user chose keeps the look's own away
void choose(const QString &look, bool accentChosen);

//* false for the default look and for a look without a file
bool active();

qreal number(const char *name, qreal fallback);
QColor color(const char *name, const QPalette &palette, const QColor &fallback = QColor());
Face face(const char *name, const QPalette &palette);

void paintFace(QPainter *painter, const QRectF &rect, const Face &face, qreal radius);
}
}
