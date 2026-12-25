/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

// raye-icons update            Raye's icons in the accent colour of the account,
//                              in the style chosen for them when there is one
// raye-icons folder '#2672d9'  a folder icon in one colour; prints its name
//
// 0: done, or nothing to do. 1: a file could not be written. 2: wrong use.

#include "lookaccent.h"
#include "overlay.h"
#include "recolour.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <QGuiApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QFile>
#include <QLockFile>
#include <QStandardPaths>

#include <cstdio>
#include <memory>

using Raye::Icons::Overlay;

namespace
{
constexpr int TurnMs = 30000;
constexpr int Rounds = 5;

//* "38,114,217" or "#2672d9", as KConfig and people write it
QColor readColor(const KConfigGroup &group, const char *key)
{
    const QString value = group.readEntry(key, QString());
    const QStringList parts = value.split(QLatin1Char(','));
    if (parts.size() < 3) {
        return QColor(value);
    }
    return QColor(parts.at(0).toInt(), parts.at(1).toInt(), parts.at(2).toInt());
}

//* the accent of the person; invalid while it is the one Raye ships
QColor pickedAccent(const KSharedConfig::Ptr &globals)
{
    const KConfigGroup general = globals->group(QStringLiteral("General"));
    const QColor picked = readColor(general, "AccentColor");
    if (picked.isValid()) {
        return picked;
    }
    // Raye writes a picked accent as a scheme, whose selection is the accent
    if (!general.readEntry("ColorScheme", QString()).endsWith(QLatin1String("Accent"))) {
        return {};
    }
    return readColor(globals->group(QStringLiteral("Colors:Selection")), "BackgroundNormal");
}

//* the accent in use; invalid while it is the one Raye ships
QColor accentOfAccount()
{
    const KSharedConfig::Ptr globals = KSharedConfig::openConfig(QStringLiteral("kdeglobals"), KConfig::NoGlobals);
    globals->reparseConfiguration();
    const KSharedConfig::Ptr shell = KSharedConfig::openConfig(QStringLiteral("rayeshellrc"), KConfig::NoGlobals);
    shell->reparseConfiguration();
    const KConfigGroup appearance = shell->group(QStringLiteral("Appearance"));
    QColor look;
    const QString name = Raye::Icons::lookFile(appearance.readEntry("Look", QString()));
    QFile file(name.isEmpty() ? QString() : QStandardPaths::locate(QStandardPaths::GenericDataLocation, name));
    if (!file.fileName().isEmpty() && file.open(QIODevice::ReadOnly)) {
        look = Raye::Icons::accentOfLook(file.readAll());
    }
    return Raye::Icons::accentInUse(pickedAccent(globals), appearance.readEntry("AccentChosen", false), look);
}

bool chosen(const char *key, bool otherwise)
{
    const KSharedConfig::Ptr globals = KSharedConfig::openConfig(QStringLiteral("kdeglobals"), KConfig::NoGlobals);
    globals->reparseConfiguration();
    return globals->group(QStringLiteral("Raye")).readEntry(key, otherwise);
}

//* the choices of Personalization > Icons; a word that is not known is none
Raye::Icons::Style styleOfAccount()
{
    using Raye::Icons::Style;
    const KSharedConfig::Ptr globals = KSharedConfig::openConfig(QStringLiteral("kdeglobals"), KConfig::NoGlobals);
    globals->reparseConfiguration();
    const KConfigGroup raye = globals->group(QStringLiteral("Raye"));
    const QString outline = raye.readEntry("IconOutline", QString()), line = raye.readEntry("IconOutlineColor", QString());
    Style style;
    style.colors = raye.readEntry("OneColorIcons", false) ? Style::Colors::One : raye.readEntry("DarkIcons", false) ? Style::Colors::Dark : Style::Colors::Normal;
    style.outline = outline == QLatin1String("thin") ? Style::Outline::Thin : outline == QLatin1String("thick") ? Style::Outline::Thick : Style::Outline::Off;
    style.line = line == QLatin1String("accent") ? Style::Line::Accent
        : line == QLatin1String("white")         ? Style::Line::White
        : line == QLatin1String("black")         ? Style::Line::Black
                                                 : Style::Line::Automatic;
    return style;
}

QList<Raye::Icons::AppPicture> appsOfAccount()
{
    QStringList data = QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation);
    const QString home = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    // the session may not name them to this service
    for (const QString &flatpak : QStringList{home + QStringLiteral("/flatpak/exports/share"), QStringLiteral("/var/lib/flatpak/exports/share")}) {
        if (!data.contains(flatpak)) {
            data.prepend(flatpak);
        }
    }
    data.removeAll(home);
    return Raye::Icons::appPictures(home, data);
}

Overlay::Result updateOnce(Overlay &overlay)
{
    const QColor accent = accentOfAccount();
    const QColor followed = chosen("IconsFollowAccent", true) ? accent : QColor();
    const Raye::Icons::Style style = styleOfAccount();
    if (!style.any()) {
        return overlay.update(followed);
    }
    const QList<Raye::Icons::AppPicture> apps = appsOfAccount();
    return overlay.update(followed, &apps, accent.isValid() ? accent : Raye::Icons::shippedAccent, style);
}

void tellPrograms()
{
    constexpr int IconGroups = 6; // KIconLoader::Desktop to KIconLoader::Dialog
    for (int group = 0; group < IconGroups; ++group) {
        QDBusMessage message =
            QDBusMessage::createSignal(QStringLiteral("/KIconLoader"), QStringLiteral("org.kde.KIconLoader"), QStringLiteral("iconChanged"));
        message << group;
        QDBusConnection::sessionBus().send(message);
    }
    // a window that is open draws its icons again when the palette is news
    QDBusMessage palette = QDBusMessage::createSignal(QStringLiteral("/KGlobalSettings"), QStringLiteral("org.kde.KGlobalSettings"), QStringLiteral("notifyChange"));
    palette << 0 << 0;
    QDBusConnection::sessionBus().send(palette);
}

int usage()
{
    std::fputs("usage: raye-icons update | folder COLOUR\n", stderr);
    return 2;
}
}

int main(int argc, char **argv)
{
    // an app's icon can hold letters, and those need a screen or this. Only
    // a style of the icons reads such ones.
    std::unique_ptr<QCoreApplication> app;
    if (styleOfAccount().any()) {
        qputenv("QT_QPA_PLATFORM", "offscreen");
        app = std::make_unique<QGuiApplication>(argc, argv);
    } else {
        app = std::make_unique<QCoreApplication>(argc, argv);
    }
    const QStringList arguments = app->arguments().mid(1);
    const QString data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    Overlay overlay(QStringLiteral("/usr/share/icons"), data + QStringLiteral("/icons"), data + QStringLiteral("/raye/accent-icons"));

    if (arguments == QStringList{QStringLiteral("update")}) {
        // one at a time: two would write the same files
        QLockFile turn(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + QStringLiteral("/raye-icons.lock"));
        turn.setStaleLockTime(0); // the lock of a program that died is freed all the same
        if (!turn.tryLock(TurnMs)) {
            std::fputs("raye-icons: another raye-icons does not end\n", stderr);
            return 1;
        }
        // the colour may change again while the icons are written
        for (int round = 0; round < Rounds; ++round) {
            switch (updateOnce(overlay)) {
            case Overlay::Result::Unchanged:
                return 0;
            case Overlay::Result::Changed:
                tellPrograms();
                if (!overlay.settle()) {
                    return 1;
                }
                break;
            case Overlay::Result::Failed:
                std::fputs("raye-icons: the icons could not be written\n", stderr);
                return 1;
            }
        }
        return 0;
    }
    if (arguments.size() == 2 && arguments.first() == QLatin1String("folder")) {
        const QColor color(arguments.last());
        if (!color.isValid()) {
            return usage();
        }
        const QString name = overlay.folder(color);
        if (name.isEmpty()) {
            return 1;
        }
        std::printf("%s\n", qPrintable(name));
        return 0;
    }
    return usage();
}
