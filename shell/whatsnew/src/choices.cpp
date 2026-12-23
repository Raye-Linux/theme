#include "choices.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

Choices::Choices(const QString &configHome)
    : m_config(configHome)
    , m_dir(configHome + QStringLiteral("/raye/whats-new"))
{
}

bool Choices::isNever() const
{
    return QFileInfo::exists(m_dir + QStringLiteral("/never"));
}

bool Choices::wasShown(const QString &version) const
{
    return QFileInfo::exists(m_dir + QLatin1Char('/') + version);
}

bool Choices::isNewAccount(const QDateTime &bootTime) const
{
    // written by raye-first-run (installer repo, app/firstrun/stamps.h)
    const QFileInfo welcome(m_config + QStringLiteral("/raye/welcome-done"));
    return !welcome.exists() || welcome.lastModified() >= bootTime;
}

bool Choices::setShown(const QString &version) const
{
    return write(version);
}

bool Choices::setNever() const
{
    return write(QStringLiteral("never"));
}

bool Choices::write(const QString &name) const
{
    if (!QDir().mkpath(m_dir))
        return false;
    QFile file(m_dir + QLatin1Char('/') + name);
    return file.open(QIODevice::WriteOnly);
}
