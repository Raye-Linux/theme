// SPDX-License-Identifier: GPL-3.0-or-later
#include "lookreader.h"

#include <KConfigGroup>

namespace {
const QString appearanceGroup = QStringLiteral("Appearance");
}

LookReader::LookReader(QObject *parent)
    : QObject(parent)
    , m_config(KSharedConfig::openConfig(QStringLiteral("rayeshellrc")))
{
    m_look = normalize(m_config->group(appearanceGroup).readEntry("Look", QString()));
    m_watcher = KConfigWatcher::create(m_config);
    connect(m_watcher.data(), &KConfigWatcher::configChanged, this, [this](const KConfigGroup &group) {
        if (group.name() == appearanceGroup)
            reload();
    });
}

QString LookReader::normalize(const QString &value)
{
    const QString v = value.trimmed().toLower();
    if (v == QLatin1String("windows10") || v == QLatin1String("10") || v == QLatin1String("win10"))
        return QStringLiteral("windows10");
    if (v == QLatin1String("windows7") || v == QLatin1String("7") || v == QLatin1String("win7"))
        return QStringLiteral("windows7");
    return QStringLiteral("windows11");
}

void LookReader::reload()
{
    m_config->reparseConfiguration();
    const QString look = normalize(m_config->group(appearanceGroup).readEntry("Look", QString()));
    if (look == m_look)
        return;
    m_look = look;
    Q_EMIT lookChanged();
}
