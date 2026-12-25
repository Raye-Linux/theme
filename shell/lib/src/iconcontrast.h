// Whether an app's icon can be told from the bar it stands on: a dark blue
// mark is lost on a blue taskbar.
//
//   visible: IconContrast.revision >= 0 && IconContrast.lost(iconSource, ShellTokens.retroBar[1], ShellTokens.retroBar[2])
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QColor>
#include <QIcon>
#include <QObject>
#include <QTimer>
#include <QVariant>
#include <qqmlregistration.h>

class IconContrast : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // counts up when the icons of the desktop change: an icon keeps its name then
    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged)

public:
    explicit IconContrast(QObject *parent = nullptr);

    int revision() const { return m_revision; }

    // `icon` is a QIcon or the name of one, `from` and `to` the ends of the
    // gradient behind it: the icon has to stand out from both
    Q_INVOKABLE static bool lost(const QVariant &icon, const QColor &from, const QColor &to);

Q_SIGNALS:
    void revisionChanged();

private Q_SLOTS:
    void iconsChanged();

private:
    QTimer m_settled;
    int m_revision = 0;
};
