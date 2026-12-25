// SPDX-License-Identifier: GPL-3.0-or-later
#include "lookreader.h"

#include "../../../../../looks/lookfile.h"

#include <KConfigGroup>

#include <QUrl>

namespace {
const QString appearanceGroup = QStringLiteral("Appearance");
const QString shapesGroup = QStringLiteral("Shapes");
}

LookReader::LookReader(QObject *parent)
    : QObject(parent)
    , m_config(KSharedConfig::openConfig(QStringLiteral("rayeshellrc")))
{
    const KConfigGroup appearance = m_config->group(appearanceGroup);
    m_look = normalize(appearance.readEntry("Look", QString()));
    m_accentChosen = appearance.readEntry("AccentChosen", false);
    m_shapes = readShapes(m_config->group(shapesGroup));
    m_watcher = KConfigWatcher::create(m_config);
    connect(m_watcher.data(), &KConfigWatcher::configChanged, this, [this](const KConfigGroup &group) {
        if (group.name() == appearanceGroup)
            reload();
        else if (group.name() == shapesGroup)
            reloadShapes();
    });
}

QString LookReader::normalize(const QString &value)
{
    return RayeLook::normalize(value);
}

QString LookReader::base(const QString &look) const
{
    return RayeLook::base(normalize(look));
}

QString LookReader::wallpaper(const QString &look) const
{
    const QString name = RayeLook::read(normalize(look)).value(QLatin1String("wallpaper")).toString();
    return name.contains(QLatin1Char('/')) ? QString() : name;
}

QString LookReader::darkPicture(const QString &look) const
{
    const QString name = wallpaper(look);
    if (name.isEmpty())
        return {};
    const QString folder = QStandardPaths::locate(QStandardPaths::GenericDataLocation,
                                                  QStringLiteral("wallpapers/%1/contents/images_dark").arg(name), QStandardPaths::LocateDirectory);
    if (folder.isEmpty() || !QFile::exists(folder + QLatin1String("/1920x1080.jpg")) || !QFile::exists(folder + QLatin1String("/3840x2160.jpg")))
        return {};
    return QUrl::fromLocalFile(folder + QLatin1Char('/')).toString();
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

    const QJsonObject data = RayeLook::read(id);
    QVariantMap found = data.value(QLatin1String("values")).toObject().toVariantMap();
    found.insert(data.value(night ? QLatin1String("night") : QLatin1String("day")).toObject().toVariantMap());
    if (!data.isEmpty()) // else the file could not be read, or not yet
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

QVariantMap LookReader::readShapes(const KConfigGroup &group)
{
    QVariantMap shapes;
    const auto percent = [&](const QString &key, const QString &name, int from, int to) {
        bool ok = false;
        const int value = group.readEntry(key, QString()).toInt(&ok);
        if (ok && value >= from && value <= to)
            shapes.insert(name, value);
    };
    percent(QStringLiteral("Corners"), QStringLiteral("corners"), 0, 200);
    percent(QStringLiteral("Opacity"), QStringLiteral("opacity"), 30, 100);
    const QString density = group.readEntry("Density", QString());
    if (density == QLatin1String("compact") || density == QLatin1String("roomy"))
        shapes.insert(QStringLiteral("density"), density);
    return shapes;
}

void LookReader::reloadShapes()
{
    m_config->reparseConfiguration();
    const QVariantMap shapes = readShapes(m_config->group(shapesGroup));
    if (shapes == m_shapes)
        return;
    m_shapes = shapes;
    Q_EMIT shapesChanged();
}
