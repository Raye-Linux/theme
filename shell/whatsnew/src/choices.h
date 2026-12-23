// What a person already saw or refused: empty files in ~/.config/raye/whats-new,
// one per version shown, and "never". The systemd units read the same files.
#pragma once

#include <QDateTime>
#include <QString>

class Choices
{
public:
    // configHome: ~/.config, or a folder of the tests
    explicit Choices(const QString &configHome);

    bool isNever() const;
    bool wasShown(const QString &version) const;
    // An account whose welcome is not finished, or was finished since this PC
    // started, has just been made: everything is new to it.
    bool isNewAccount(const QDateTime &bootTime) const;

    // false when it could not be written
    bool setShown(const QString &version) const;
    bool setNever() const;

private:
    bool write(const QString &name) const;

    QString m_config;
    QString m_dir;
};
