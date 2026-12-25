// The look every Raye app follows: rayeshellrc [Appearance] Look, read
// and followed live (Settings and the first-run window write it with
// KConfig::Notify). Tokens.look comes from here.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <KConfigGroup>
#include <KConfigWatcher>
#include <KSharedConfig>
#include <QHash>
#include <QObject>
#include <QVariantMap>

class LookReader : public QObject
{
    Q_OBJECT
    // "windows11", "windows10", "windows7", "retro" or a look that only has a file
    Q_PROPERTY(QString look READ look NOTIFY lookChanged)
    // the user picked the accent, be it the default one: a look's own stays away
    Q_PROPERTY(bool accentChosen READ accentChosen NOTIFY lookChanged)

    // what the person chose in [Shapes], laid over any look: "corners"
    // (0..200 %), "opacity" (30..100 %), "density" ("compact", "roomy").
    // Only the keys that are there; a wrong value counts as absent.
    Q_PROPERTY(QVariantMap shapes READ shapes NOTIFY shapesChanged)

public:
    explicit LookReader(QObject *parent = nullptr);

    QString look() const { return m_look; }
    bool accentChosen() const { return m_accentChosen; }
    QVariantMap shapes() const { return m_shapes; }
    // the shell's table: windows10, 10 and win10 are Windows 10; windows7,
    // 7 and win7 are Windows 7; anything else is Windows 11
    static QString normalize(const QString &value);
    // the one of the first four whose layout a look has ("like" in its file)
    Q_INVOKABLE QString base(const QString &look) const;
    // the folder of the wallpaper a look brings, or ""
    Q_INVOKABLE QString wallpaper(const QString &look) const;
    // the address of the folder with the dark version of that wallpaper, in
    // the two sizes of the sign-in; "" when they are not there
    Q_INVOKABLE QString darkPicture(const QString &look) const;
    // what the look's own file (raye/looks/<look>/look.json) changes, by
    // day or by night: Tokens' names and values. Empty for the default
    // look, whose file does not exist and is never looked for. Read once.
    Q_INVOKABLE QVariantMap values(const QString &look, bool night);

Q_SIGNALS:
    void lookChanged();
    void shapesChanged();

private:
    void reload();
    void reloadShapes();
    static QVariantMap readShapes(const KConfigGroup &group);

    KSharedConfigPtr m_config;
    KConfigWatcher::Ptr m_watcher;
    QString m_look;
    bool m_accentChosen = false;
    QVariantMap m_shapes;
    QHash<QString, QVariantMap> m_values;
};
