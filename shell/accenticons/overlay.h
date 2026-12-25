/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include "iconstyle.h"
#include "onecolor.h"

#include <QColor>
#include <QSet>
#include <QString>
#include <QStringList>

namespace Raye::Icons
{
//* The icons of Raye's packages in the person's accent, kept in the
//* person's own icon folder, where every program looks first. Only the
//* files this class wrote are ever replaced or removed.
class Overlay
{
public:
    //* `system`: /usr/share/icons; `user`: ~/.local/share/icons; `state`: a folder of our own
    Overlay(const QString &system, const QString &user, const QString &state);

    enum class Result { Unchanged, Changed, Failed };

    //* An invalid accent, or the shipped one, takes the icons away again.
    //* Nothing is read beyond a small note when nothing changed since the last time.
    //* Changed: the icons are there to be shown, settle() is still to be called.
    //* `apps`: the apps to draw in the style of the person, with `stroke` as
    //* the accent; null: every icon is shown as it comes.
    Result update(const QColor &accent, const QList<AppPicture> *apps = nullptr, const QColor &stroke = QColor(),
                  const Style &style = Style{Style::Colors::One});

    //* Notes that the update is done, once the icons are safe on the disk. A PC
    //* switched off before that does the update again.
    bool settle();

    //* the name of a folder icon in this colour, made when it is not there yet; empty on failure
    QString folder(const QColor &color);

private:
    //* the pictures made, by the file they stand for, and the names that show each
    struct Drawings {
        QHash<QString, QByteArray> pictures;
        QHash<QString, QString> targets;
        QStringList names;

        void add(const QString &name, const QString &target)
        {
            names << name;
            targets.insert(name, target);
        }
    };

    QString root() const;
    QString stamp(const QColor &accent, const QList<AppPicture> *apps, const QColor &stroke, const Style &style, const QStringList *own) const;
    QStringList written() const;
    void drawInOneColor(const QList<AppPicture> &apps, const QColor &stroke, const Style &style, Drawings &out) const;
    void drawApps(const QList<AppPicture> &apps, const QColor &accent, const QColor &stroke, const Style &style, Drawings &out) const;
    void drawPlaces(const QColor &accent, const QColor &stroke, const Style &style, Drawings &out) const;

    //* the folder of the icons with a hat; empty on any other day than the holidays
    QString hats() const;
    //* the icons of that folder the person has a picture of their own for
    QStringList ownPictures(const QString &hats, const QSet<QString> &ours) const;
    //* the hats in the accent, all but `leaveOut`; null: none at all
    void drawHats(const QString &hats, const QColor &accent, const QStringList *leaveOut, Drawings &out) const;

    QString m_system;
    QString m_user;
    QString m_state;
    QString m_pending;
};
}
