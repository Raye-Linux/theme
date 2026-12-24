// Whether an app's icon can be told from the bar it stands on: a dark blue
// mark is lost on a blue taskbar.
//
//   visible: IconContrast.lost(iconSource, ShellTokens.retroBar[1], ShellTokens.retroBar[2])
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QColor>
#include <QIcon>
#include <QObject>
#include <QVariant>
#include <qqmlregistration.h>

class IconContrast : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    explicit IconContrast(QObject *parent = nullptr);

    // `icon` is a QIcon or the name of one, `from` and `to` the ends of the
    // gradient behind it: the icon has to stand out from both
    Q_INVOKABLE static bool lost(const QVariant &icon, const QColor &from, const QColor &to);
};
