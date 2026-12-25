/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

// What the look in use changes: raye/looks/<look>/look.json (see
// looks/README.md). The default look has no file: everything here then
// answers the fallback and nothing is read.

#include <QColor>
#include <QLinearGradient>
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

//* the one of Raye's first four looks whose layout a look has
QString base(const QString &look);

//* reads the file of the look; an accent the user chose keeps the look's own away
void choose(const QString &look, bool accentChosen);

//* false for the default look and for a look without a file
bool active();

qreal number(const char *name, qreal fallback);
QColor color(const char *name, const QPalette &palette, const QColor &fallback = QColor());
Face face(const char *name, const QPalette &palette);

//* what the person chose for every look: rayeshellrc [Shapes], see
//* Settings > Personalization > Shapes. -1 or an empty density: not chosen.
struct Shapes {
    int corners = -1; //!< % of Raye's own corners, 0 to 200
    int opacity = -1; //!< % of menus and other see-through surfaces, 30 to 100
    QString density; //!< "compact" or "roomy"
    bool operator==(const Shapes &) const = default;
};
//* the shapes in use; checked() drops a value out of its range
Shapes &shapes();
Shapes checked(Shapes shapes);

//* the corner to draw: the person's, else the look's
int rounded(int standard, qreal look);
//* the height to use: the person's density, else the look's
int sized(qreal look, int compact, int roomy);

//* the four shades of a face, from the top of rect to its bottom
QLinearGradient gradient(const QRectF &rect, const Face &face);

void paintFace(QPainter *painter, const QRectF &rect, const Face &face, qreal radius);

//* a row of buttons: a light line above, a dark one below
void paintBar(QPainter *painter, const QRectF &rect, const Face &face);
}
}
