/*
 * SPDX-FileCopyrightText: 2014 Hugo Pereira Da Costa <hugo.pereira@free.fr>
 *
 * SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
 */

#include "rayesettingsprovider.h"

#include "rayedecorationmetrics.h"
#include "rayeexceptionlist.h"

#include "../../looks/lookfile.h"

#include <QRegularExpression>
#include <QTextStream>

namespace Raye
{
SettingsProvider *SettingsProvider::s_self = nullptr;

//__________________________________________________________________
SettingsProvider::SettingsProvider()
    : m_config(KSharedConfig::openConfig(QStringLiteral("rayerc")))
    , m_shellConfig(KSharedConfig::openConfig(QStringLiteral("rayeshellrc"), KConfig::CascadeConfig))
    , m_globalConfig(KSharedConfig::openConfig(QStringLiteral("kdeglobals"), KConfig::CascadeConfig))
    , m_kwinConfig(KSharedConfig::openConfig(QStringLiteral("kwinrc"), KConfig::CascadeConfig))
{
    // the glass frame of the Windows 7 look turns plain with the transparency effects off
    m_globalWatcher = KConfigWatcher::create(m_globalConfig);
    connect(m_globalWatcher.data(), &KConfigWatcher::configChanged, this, [this](const KConfigGroup &group) {
        if (group.name() != QLatin1String("Raye")) {
            return;
        }
        const bool was = m_transparencyEffects;
        readTransparencyEffects();
        if (was != m_transparencyEffects) {
            Q_EMIT lookChanged();
        }
    });
    // and with KWin's blur off, as raye-light-mode leaves it on a slow PC
    m_kwinWatcher = KConfigWatcher::create(m_kwinConfig);
    connect(m_kwinWatcher.data(), &KConfigWatcher::configChanged, this, [this](const KConfigGroup &group) {
        if (group.name() != QLatin1String("Plugins")) {
            return;
        }
        const bool was = m_transparencyEffects;
        readTransparencyEffects();
        if (was != m_transparencyEffects) {
            Q_EMIT lookChanged();
        }
    });
    readTransparencyEffects();
    // Raye Settings writes the look with KConfig::Notify: windows follow at once
    m_shellWatcher = KConfigWatcher::create(m_shellConfig);
    connect(m_shellWatcher.data(), &KConfigWatcher::configChanged, this, [this](const KConfigGroup &group) {
        if (group.name() != QLatin1String("Appearance") && group.name() != QLatin1String("Shapes")) {
            return;
        }
        if (readLook()) {
            Q_EMIT lookChanged();
        }
    });
    reconfigure();
}

//__________________________________________________________________
bool SettingsProvider::readLook()
{
    const DecorationMetrics::Look was = m_look;
    const int wasCorners = m_corners;
    const Flat::Frame wasFlat = m_flat;
    const KConfigGroup appearance = m_shellConfig->group(QStringLiteral("Appearance"));
    const QString id = RayeLook::normalize(appearance.readEntry("Look", QString()));
    m_look = DecorationMetrics::lookFor(RayeLook::base(id));
    m_flat = RayeLook::builtIn(id) ? Flat::Frame() : Flat::read(id, appearance.readEntry("AccentChosen", false));
    const int corners = m_shellConfig->group(QStringLiteral("Shapes")).readEntry("Corners", -1);
    m_corners = corners > 200 ? -1 : qMax(corners, -1);
    return was != m_look || wasCorners != m_corners || !(wasFlat == m_flat);
}

//__________________________________________________________________
void SettingsProvider::readTransparencyEffects()
{
    m_transparencyEffects = m_globalConfig->group(QStringLiteral("Raye")).readEntry("TransparencyEffects", true)
        && m_kwinConfig->group(QStringLiteral("Plugins")).readEntry("blurEnabled", true);
}

//__________________________________________________________________
bool SettingsProvider::transparencyEffects() const
{
    return m_transparencyEffects;
}

//__________________________________________________________________
DecorationMetrics::Look SettingsProvider::look() const
{
    return m_look;
}

//__________________________________________________________________
bool SettingsProvider::windows10() const
{
    return m_look == DecorationMetrics::Look::Windows10;
}

//__________________________________________________________________
bool SettingsProvider::windows7() const
{
    return m_look == DecorationMetrics::Look::Windows7;
}

//__________________________________________________________________
bool SettingsProvider::retro() const
{
    return m_look == DecorationMetrics::Look::Retro;
}

//__________________________________________________________________
SettingsProvider::~SettingsProvider()
{
    s_self = nullptr;
}

//__________________________________________________________________
SettingsProvider *SettingsProvider::self()
{
    // TODO: this is not thread safe!
    if (!s_self) {
        s_self = new SettingsProvider();
    }

    return s_self;
}

//__________________________________________________________________
void SettingsProvider::reconfigure()
{
    if (!m_defaultSettings) {
        m_defaultSettings = InternalSettingsPtr(new InternalSettings());
        m_defaultSettings->setCurrentGroup(QStringLiteral("Windeco"));
    }

    m_defaultSettings->load();

    const bool wasTransparent = m_transparencyEffects;
    m_shellConfig->reparseConfiguration();
    const bool otherLook = readLook();
    m_globalConfig->reparseConfiguration();
    m_kwinConfig->reparseConfiguration();
    readTransparencyEffects();
    if (otherLook || wasTransparent != m_transparencyEffects) {
        Q_EMIT lookChanged();
    }

    m_config->reparseConfiguration();
    ExceptionList exceptions;
    exceptions.readConfig(m_config);
    m_exceptions = exceptions.get();
}

//__________________________________________________________________
InternalSettingsPtr SettingsProvider::internalSettings(Decoration *decoration) const
{
    QString windowTitle;
    QString windowClass;

    for (auto internalSettings : std::as_const(m_exceptions)) {
        // discard disabled exceptions
        if (!internalSettings->enabled()) {
            continue;
        }

        // discard exceptions with empty exception pattern
        if (internalSettings->exceptionPattern().isEmpty()) {
            continue;
        }

        /*
        decide which value is to be compared
        to the regular expression, based on exception type
        */
        QString value;
        switch (internalSettings->exceptionType()) {
        case InternalSettings::ExceptionWindowTitle: {
            value = windowTitle.isEmpty() ? (windowTitle = decoration->window()->caption()) : windowTitle;
            break;
        }

        default:
        case InternalSettings::ExceptionWindowClassName: {
            value = windowClass.isEmpty() ? (windowClass = decoration->window()->windowClass()) : windowClass;
            break;
        }
        }

        // check matching
        QRegularExpression rx(internalSettings->exceptionPattern());
        if (rx.match(value).hasMatch()) {
            return internalSettings;
        }
    }

    return m_defaultSettings;
}

}
