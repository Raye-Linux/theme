/*
 * SPDX-FileCopyrightText: 2014 Hugo Pereira Da Costa <hugo.pereira@free.fr>
 *
 * SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
 */

#pragma once

#include "raye.h"
#include "rayedecoration.h"
#include "rayedecorationmetrics.h"
#include "rayeflat.h"
#include "rayesettings.h"

#include <KConfigWatcher>
#include <KSharedConfig>

#include <QObject>

namespace Raye
{
class SettingsProvider : public QObject
{
    Q_OBJECT

public:
    //* destructor
    ~SettingsProvider();

    //* singleton
    static SettingsProvider *self();

    //* internal settings for given decoration
    InternalSettingsPtr internalSettings(Decoration *) const;

    //* the window corners the person chose, in % of Raye's own; -1: the look's
    int corners() const
    {
        return m_corners;
    }

    //* [Appearance] Look of rayeshellrc
    DecorationMetrics::Look look() const;
    bool windows10() const;
    bool windows7() const;
    bool retro() const;
    //* the flat frame of the look, if it has one
    const Flat::Frame &flat() const
    {
        return m_flat;
    }

    //* kdeglobals [Raye] TransparencyEffects (Settings > Personalization > Colors), true when not set
    bool transparencyEffects() const;

Q_SIGNALS:
    //* the look or the transparency effects changed: every decoration reconfigures
    void lookChanged();

public Q_SLOTS:

    //* reconfigure
    void reconfigure();

private:
    //* constructor
    SettingsProvider();

    //* default configuration
    InternalSettingsPtr m_defaultSettings;

    //* exceptions
    InternalSettingsList m_exceptions;

    //* config object
    KSharedConfigPtr m_config;

    //* the shell's options (rayeshellrc), for the look
    KSharedConfigPtr m_shellConfig;
    KConfigWatcher::Ptr m_shellWatcher;
    DecorationMetrics::Look m_look = DecorationMetrics::Look::Windows11;
    //* [Shapes] Corners in %, the person's own; -1: the look's
    int m_corners = -1;
    Flat::Frame m_flat;
    //* true when something changed
    bool readLook();

    //* kdeglobals, for the transparency effects
    KSharedConfigPtr m_globalConfig;
    KConfigWatcher::Ptr m_globalWatcher;
    KSharedConfigPtr m_kwinConfig;
    KConfigWatcher::Ptr m_kwinWatcher;
    bool m_transparencyEffects = true;
    void readTransparencyEffects();

    //* singleton
    static SettingsProvider *s_self;
};

}
