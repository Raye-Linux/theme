// The list of installed apps (KDE's ksycoca cache) as the shell finds it.
// Without an app in it, Start and All apps are empty and nothing can be
// pinned, and Plasma keeps such a list until an app is installed.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QObject>
#include <qqmlregistration.h>

class AppList : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    explicit AppList(QObject *parent = nullptr);

    static bool isEmpty();
    // Makes an empty list again in the background, once in a session: a PC
    // where that does not help is left alone. True when it started.
    Q_INVOKABLE bool rebuildIfEmpty();

Q_SIGNALS:
    void rebuilt();

private:
    bool m_tried = false;
};
