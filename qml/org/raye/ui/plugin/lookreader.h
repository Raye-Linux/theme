// The look every Raye app follows: rayeshellrc [Appearance] Look, read
// and followed live (Settings and the first-run window write it with
// KConfig::Notify). Tokens.look comes from here.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <KConfigWatcher>
#include <KSharedConfig>
#include <QHash>
#include <QObject>
#include <QVariantMap>

class LookReader : public QObject
{
    Q_OBJECT
    // "windows11", "windows10" or "windows7"
    Q_PROPERTY(QString look READ look NOTIFY lookChanged)

public:
    explicit LookReader(QObject *parent = nullptr);

    QString look() const { return m_look; }
    // the shell's table: windows10, 10 and win10 are Windows 10; windows7,
    // 7 and win7 are Windows 7; anything else is Windows 11
    static QString normalize(const QString &value);
    // what the look's own file (raye/looks/<look>/look.json) changes, by
    // day or by night: Tokens' names and values. Empty for the default
    // look, whose file does not exist and is never looked for. Read once.
    Q_INVOKABLE QVariantMap values(const QString &look, bool night);

Q_SIGNALS:
    void lookChanged();

private:
    void reload();

    KSharedConfigPtr m_config;
    KConfigWatcher::Ptr m_watcher;
    QString m_look;
    QHash<QString, QVariantMap> m_values;
};
