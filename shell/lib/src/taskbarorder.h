// The order of the apps on the taskbar, one for every bar: the pinned and
// the open ones together. Kept in rayeshellrc the moment a button is
// dropped ([Taskbar] AppsOrder, and Pinned for the pinned ones alone), so
// an app opened again comes back to the place it was given.
//
// An app is its key: its desktop id in small letters, without ".desktop".
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QHash>
#include <QObject>
#include <QSet>
#include <QStringList>

class ShellSettings;

namespace TaskbarOrderLogic
{
QString key(const QString &desktopId);

// `order` with the pins in the order of `pins`: they change places among
// themselves, the open apps between them stay. A pin not in it goes after
// the pin before it.
QStringList withPins(const QStringList &order, const QStringList &pins);

// `order` with `key` right before or right after `other`
QStringList moved(const QStringList &order, const QString &key, const QString &other, bool after);

// the desktop ids of `ids` as `order` has them
QStringList arranged(const QStringList &ids, const QStringList &order);
}

class TaskbarOrder : public QObject
{
    Q_OBJECT

public:
    // the one the bars of these settings share
    static TaskbarOrder *of(ShellSettings *settings);

    QStringList order() const;

    // what a bar shows now. A new app goes to the end; one that was never
    // given a place loses its own once no bar shows it.
    void setShown(const QObject *bar, const QStringList &keys);

    void move(const QString &key, const QString &other, bool after);
    // the apps pinned from now on, whatever the order they are given in
    void setPinned(const QStringList &desktopIds);

    // the windows of one app with a button each: the order they were given
    int windowRank(const QString &windowId) const;
    void setWindows(const QStringList &windowIds);

Q_SIGNALS:
    void changed();

private:
    explicit TaskbarOrder(ShellSettings *settings);
    void read();
    // pinned, or on a bar now
    bool inUse(const QString &key) const;
    // the pins from now on; true when one was taken away. Its place was the
    // pin's, so it is lost: at once, or when the app closes.
    bool changePins(const QStringList &pins);
    void save(const QStringList &pinned);

    ShellSettings *m_settings;
    QStringList m_order;
    QStringList m_pins;
    QStringList m_saved;
    QStringList m_windows;
    // unpinned and not dragged since
    QSet<QString> m_unpinned;
    QHash<const QObject *, QSet<QString>> m_shown;
    bool m_saving = false;
};
