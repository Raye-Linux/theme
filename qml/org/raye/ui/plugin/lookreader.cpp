// SPDX-License-Identifier: GPL-3.0-or-later
#include "lookreader.h"

#include <KConfigGroup>

#include <QDebug>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

namespace {
const QString appearanceGroup = QStringLiteral("Appearance");
}

LookReader::LookReader(QObject *parent)
    : QObject(parent)
    , m_config(KSharedConfig::openConfig(QStringLiteral("rayeshellrc")))
{
    const KConfigGroup appearance = m_config->group(appearanceGroup);
    m_look = normalize(appearance.readEntry("Look", QString()));
    m_accentChosen = appearance.readEntry("AccentChosen", false);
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

QVariantMap LookReader::values(const QString &look, bool night)
{
    const QString id = normalize(look);
    if (id == QLatin1String("windows11"))
        return {};
    const QString key = id + (night ? QLatin1String("/night") : QLatin1String("/day"));
    const auto known = m_values.constFind(key);
    if (known != m_values.constEnd())
        return *known;

    QVariantMap found;
    QFile file(QStandardPaths::locate(QStandardPaths::GenericDataLocation, QStringLiteral("raye/looks/%1/look.json").arg(id)));
    if (file.open(QIODevice::ReadOnly)) {
        QJsonParseError error;
        const QJsonObject data = QJsonDocument::fromJson(file.readAll(), &error).object();
        if (error.error != QJsonParseError::NoError)
            qWarning() << file.fileName() << "is not a look:" << error.errorString();
        found = data.value(QLatin1String("values")).toObject().toVariantMap();
        found.insert(data.value(night ? QLatin1String("night") : QLatin1String("day")).toObject().toVariantMap());
    }
    m_values.insert(key, found);
    return found;
}

void LookReader::reload()
{
    m_config->reparseConfiguration();
    const KConfigGroup appearance = m_config->group(appearanceGroup);
    const QString look = normalize(appearance.readEntry("Look", QString()));
    const bool accentChosen = appearance.readEntry("AccentChosen", false);
    if (look == m_look && accentChosen == m_accentChosen)
        return;
    m_look = look;
    m_accentChosen = accentChosen;
    Q_EMIT lookChanged();
}
