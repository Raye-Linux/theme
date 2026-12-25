// SPDX-License-Identifier: GPL-3.0-or-later

#include "shellsettings.h"

#include "looksound.h"

#include "../../../looks/lookfile.h"

#include <KConfigGroup>

#include <QRegularExpression>
#include <QUrl>

using namespace Qt::StringLiterals;

namespace
{

enum class Kind { Choice, Bool, Int, DesktopIds, Tokens, Strings, Text, Time };

struct Key {
    const char *group;
    const char *key;
    Kind kind;
    // the default, written the way the file writes it
    const char *fallback;
    // Choice: the allowed values, then "alias=value" pairs after a "|"
    const char *values = nullptr;
};

// Every key of rayeshellrc. Keep it the same as shell/lib/rayeshellrc
// (the tests check it) and as shell.md 3.21.
constexpr Key Table[] = {
    {"Appearance", "Look", Kind::Choice, "windows11", "windows11,windows10,windows7,retro|11=windows11,10=windows10,7=windows7,win11=windows11,win10=windows10,win7=windows7"},
    {"Taskbar", "Alignment", Kind::Choice, "center", "center,left"},
    // "auto" follows the look (centre for Windows 11, left for Windows 10);
    // the person's own choice then holds for either look
    {"Taskbar", "AlignIcons", Kind::Choice, "auto", "auto,center,left"},
    // icon size in pixels, and the bar's height (the button is 8 less)
    {"Taskbar", "IconSize", Kind::Int, "24", "16,40"},
    {"Taskbar", "BarHeight", Kind::Int, "48", "40,72"},
    // the screen edge the bar sits on
    {"Taskbar", "Position", Kind::Choice, "bottom", "bottom,top,left,right"},
    {"Taskbar", "Style", Kind::Choice, "auto", "auto,attached,floating"},
    // read through taskbarOrder(), which completes it
    {"Taskbar", "Order", Kind::Tokens, "start,apps,tray,quick,clock", "start,apps,tray,quick,clock"},
    {"Taskbar", "Logo", Kind::Choice, "eye", "eye,triangle,dots,ring,star"},
    {"Taskbar", "Search", Kind::Choice, "box", "box,iconlabel,icon,hidden"},
    {"Taskbar", "TaskView", Kind::Bool, "true"},
    {"Taskbar", "Widgets", Kind::Bool, "false"},
    {"Taskbar", "AutoHide", Kind::Bool, "false"},
    {"Taskbar", "Badges", Kind::Bool, "true"},
    {"Taskbar", "BatteryPercent", Kind::Bool, "false"},
    {"Taskbar", "Flashing", Kind::Bool, "true"},
    {"Taskbar", "AllDisplays", Kind::Bool, "false"},
    {"Taskbar", "MultiDisplayApps", Kind::Choice, "all", "all,main-and-open,open|mainandopen=main-and-open"},
    {"Taskbar", "ShareWindow", Kind::Bool, "false"},
    {"Taskbar", "ShowDesktopCorner", Kind::Bool, "true"},
    {"Taskbar", "Bell", Kind::Bool, "true"},
    {"Taskbar", "Combine", Kind::Choice, "always", "always,full,never|whenfull=full"},
    {"Taskbar", "SmallButtons", Kind::Choice, "never", "never,always,full|whenfull=full"},
    {"Taskbar", "RecentSearches", Kind::Bool, "true"},
    {"Taskbar", "EndTask", Kind::Bool, "false"},
    {"Taskbar", "Pinned", Kind::DesktopIds,
     "org.kde.dolphin.desktop,firefox.desktop,org.raye.store.desktop,org.raye.settings.desktop,raye-community.desktop"},
    {"Taskbar", "AppsOrder", Kind::Strings, ""},
    {"Tray", "HiddenMenu", Kind::Bool, "true"},
    {"Tray", "Shown", Kind::Strings, ""},
    {"Tray", "Hidden", Kind::Strings, ""},
    {"Start", "Layout", Kind::Choice, "default", "default,pins,recommendations|morepins=pins,morerecommended=recommendations"},
    {"Start", "IconSize", Kind::Choice, "normal", "normal,large"},
    {"Start", "Style", Kind::Choice, "auto", "auto,grid,tiles,columns"},
    {"Start", "Size", Kind::Choice, "normal", "small,normal,large"},
    {"Start", "Sections", Kind::Tokens, "pinned,recommended", "pinned,recommended"},
    {"Start", "RecentApps", Kind::Bool, "true"},
    {"Start", "MostUsed", Kind::Bool, "false"},
    {"Start", "Recommended", Kind::Bool, "true"},
    {"Start", "Folders", Kind::Tokens, "settings,files",
     "settings,files,documents,downloads,music,pictures,videos,network,personal"},
    {"Start", "AllView", Kind::Choice, "category", "category,grid,list"},
    {"Start", "Pinned", Kind::DesktopIds,
     "org.kde.dolphin.desktop,firefox.desktop,org.raye.store.desktop,org.raye.settings.desktop,"
     "org.kde.konsole.desktop,org.kde.kate.desktop,org.kde.kcalc.desktop,org.kde.gwenview.desktop,"
     "org.kde.haruna.desktop,org.kde.elisa.desktop,"
     "org.raye.taskmanager.desktop"},
    {"Start", "PinnedFolders", Kind::Text, ""},
    {"Start", "RestartNeeded", Kind::Tokens, ""},
    {"Start", "Tiles", Kind::Text, ""},
    {"Start", "TileColumns", Kind::Choice, "auto", "auto,1,2,3"},
    {"Clock", "ShowSeconds", Kind::Bool, "false"},
    {"Clock", "ShowDate", Kind::Bool, "true"},
    {"Clock", "Use24h", Kind::Choice, "auto", "auto,true,false"},
    {"Clock", "DateFormat", Kind::Choice, "short", "short,weekday,medium,long,iso"},
    {"Clock", "Lines", Kind::Choice, "two", "two,one"},
    {"Clock", "FocusTimer", Kind::Bool, "true"},
    {"Focus", "Until", Kind::Time, ""},
    {"QuickSettings", "Tiles", Kind::Tokens, "wifi,bluetooth,airplane,energysaver,nightlight,accessibility"},
    {"Notifications", "ToastSeconds", Kind::Int, "5", "1,300"},
    {"Notifications", "LockBadges", Kind::Bool, "true"},
    {"Sound", "VolumeChime", Kind::Bool, "true"},
    {"Search", "Recent", Kind::Strings, ""},
};

// the taskbar of the Windows 10 look, in pixels
constexpr int BarHeight10 = 40; // also the Windows 7 look

const Key *find(const QString &group, const QString &key)
{
    for (const Key &k : Table) {
        if (group == QLatin1String(k.group) && key == QLatin1String(k.key))
            return &k;
    }
    return nullptr;
}

QStringList splitList(const QString &text)
{
    return text.split(u',', Qt::SkipEmptyParts);
}

bool toBool(const QString &text, bool *ok)
{
    const QString t = text.trimmed().toLower();
    *ok = true;
    if (t == u"true"_s || t == u"1"_s || t == u"yes"_s || t == u"on"_s)
        return true;
    if (t == u"false"_s || t == u"0"_s || t == u"no"_s || t == u"off"_s)
        return false;
    *ok = false;
    return false;
}

QStringList unique(const QStringList &in)
{
    QStringList out;
    for (const QString &s : in) {
        if (!out.contains(s))
            out << s;
    }
    return out;
}

// what a value of the file becomes: checked, or the default
QVariant check(const Key &k, const QString &raw, const QStringList &rawList)
{
    switch (k.kind) {
    case Kind::Choice: {
        const QStringList parts = QString::fromLatin1(k.values).split(u'|');
        const QStringList allowed = parts[0].split(u',');
        const QString v = raw.trimmed().toLower();
        if (allowed.contains(v))
            return v;
        if (parts.size() > 1) {
            for (const QString &alias : parts[1].split(u',')) {
                const auto pair = alias.split(u'=');
                if (pair.size() == 2 && pair[0] == v)
                    return pair[1];
            }
        }
        // a look that is only a file (looks/README.md)
        if (QLatin1String(k.key) == "Look"_L1)
            return RayeLook::normalize(v);
        return QString::fromLatin1(k.fallback);
    }
    case Kind::Bool: {
        bool ok = false;
        const bool v = toBool(raw, &ok);
        if (ok)
            return v;
        return QString::fromLatin1(k.fallback) == u"true"_s;
    }
    case Kind::Int: {
        const QStringList range = QString::fromLatin1(k.values).split(u',');
        bool ok = false;
        const int v = raw.trimmed().toInt(&ok);
        if (ok && v >= range[0].toInt() && v <= range[1].toInt())
            return v;
        return QString::fromLatin1(k.fallback).toInt();
    }
    case Kind::DesktopIds: {
        QStringList out;
        for (const QString &s : rawList) {
            const QString id = s.trimmed();
            if (ShellSettings::isDesktopId(id))
                out << id;
        }
        return unique(out);
    }
    case Kind::Tokens: {
        const QStringList allowed = k.values ? QString::fromLatin1(k.values).split(u',') : QStringList();
        QStringList out;
        for (const QString &s : rawList) {
            const QString id = s.trimmed();
            if (ShellSettings::isToken(id) && (allowed.isEmpty() || allowed.contains(id)))
                out << id;
        }
        out = unique(out);
        // a single reason, not a list
        if (QLatin1String(k.key) == "RestartNeeded"_L1)
            return out.size() == 1 && rawList.size() == 1 ? out.first() : QString();
        return out;
    }
    case Kind::Strings: {
        QStringList out;
        for (const QString &s : rawList) {
            if (!s.trimmed().isEmpty())
                out << s;
        }
        return unique(out);
    }
    case Kind::Text:
        return raw;
    case Kind::Time: {
        const QDateTime t = QDateTime::fromString(raw.trimmed(), Qt::ISODate);
        return t.isValid() ? t : QDateTime();
    }
    }
    return {};
}

QVariant readKey(const KConfigGroup &g, const Key &k)
{
    const QString raw = g.readEntry(k.key, QString::fromLatin1(k.fallback));
    const QStringList list = g.readEntry(k.key, splitList(QString::fromLatin1(k.fallback)));
    return check(k, raw, list);
}

} // namespace

ShellSettings::ShellSettings(QObject *parent)
    : ShellSettings(KSharedConfig::openConfig(u"rayeshellrc"_s, KConfig::CascadeConfig), parent)
{
}

ShellSettings::ShellSettings(KSharedConfig::Ptr config, QObject *parent)
    : QObject(parent)
    , m_config(std::move(config))
{
    watch();
}

void ShellSettings::watch()
{
    m_watcher = KConfigWatcher::create(m_config);
    connect(m_watcher.data(), &KConfigWatcher::configChanged, this,
            [this](const KConfigGroup &group, const QByteArrayList &names) {
                QStringList keys;
                for (const QByteArray &n : names)
                    keys << QString::fromUtf8(n);
                notifyGroup(group.name());
                Q_EMIT changed(group.name(), keys);
                if (group.name() == u"Appearance"_s && keys.contains(u"Look"_s))
                    LookSound::follow(look(), KSharedConfig::openConfig(u"kdeglobals"_s));
            });
    m_kwin = KSharedConfig::openConfig(u"kwinrc"_s);
    m_kwinWatcher = KConfigWatcher::create(m_kwin);
    connect(m_kwinWatcher.data(), &KConfigWatcher::configChanged, this, [this](const KConfigGroup &group) {
        if (group.name() == u"Wayland"_s)
            Q_EMIT onScreenKeyboardChanged();
    });
}

bool ShellSettings::onScreenKeyboard() const
{
    const KConfigGroup group = m_kwin->group(u"Wayland"_s);
    return !group.readEntry("InputMethod", QString()).isEmpty() && group.readEntry("VirtualKeyboardEnabled", true);
}

void ShellSettings::notifyGroup(const QString &group)
{
    if (group == u"Appearance"_s) {
        Q_EMIT lookChanged();
        // the alignment in use, the search box, Start and the focus timer change with it
        Q_EMIT taskbarChanged();
        Q_EMIT startChanged();
        Q_EMIT clockChanged();
    } else if (group == u"Taskbar"_s) {
        Q_EMIT taskbarChanged();
        // RecentSearches off hides the list
        Q_EMIT searchChanged();
    } else if (group == u"Tray"_s) {
        Q_EMIT trayChanged();
    } else if (group == u"Start"_s) {
        Q_EMIT startChanged();
    } else if (group == u"Clock"_s) {
        Q_EMIT clockChanged();
    } else if (group == u"Focus"_s) {
        Q_EMIT focusChanged();
    } else if (group == u"QuickSettings"_s) {
        Q_EMIT quickSettingsChanged();
    } else if (group == u"Notifications"_s) {
        Q_EMIT notificationsChanged();
    } else if (group == u"Sound"_s) {
        Q_EMIT soundChanged();
    } else if (group == u"Search"_s) {
        Q_EMIT searchChanged();
    } else if (group == u"JumpLists"_s) {
        Q_EMIT jumpListsChanged();
    }
}

void ShellSettings::reload()
{
    m_config->reparseConfiguration();
    for (const char *g : {"Appearance", "Taskbar", "Tray", "Start", "Clock", "Focus", "QuickSettings", "Notifications", "Sound", "Search", "JumpLists"})
        notifyGroup(QString::fromLatin1(g));
}

KSharedConfig::Ptr ShellSettings::config() const
{
    return m_config;
}

QVariant ShellSettings::value(const QString &group, const QString &key) const
{
    const Key *k = find(group, key);
    if (!k)
        return {};
    return readKey(m_config->group(group), *k);
}

QVariant ShellSettings::defaultValue(const QString &group, const QString &key)
{
    const Key *k = find(group, key);
    if (!k)
        return {};
    const QString raw = QString::fromLatin1(k->fallback);
    return check(*k, raw, splitList(raw));
}

QStringList ShellSettings::keys()
{
    QStringList out;
    for (const Key &k : Table)
        out << QLatin1String(k.group) + u'/' + QLatin1String(k.key);
    return out;
}

bool ShellSettings::isDesktopId(const QString &id)
{
    static const QRegularExpression re(u"^[A-Za-z0-9_][A-Za-z0-9._+-]{0,200}\\.desktop$"_s);
    return re.match(id).hasMatch() && !id.contains(u".."_s);
}

bool ShellSettings::isToken(const QString &id)
{
    static const QRegularExpression re(u"^[a-z0-9][a-z0-9-]{0,63}$"_s);
    return re.match(id).hasMatch();
}

void ShellSettings::write(const QString &group, const QString &key, const QVariant &value)
{
    KConfigGroup g = m_config->group(group);
    if (value.metaType().id() == QMetaType::QStringList)
        g.writeEntry(key, value.toStringList(), KConfig::Notify);
    else
        g.writeEntry(key, value.toString(), KConfig::Notify);
    m_config->sync();
    notifyGroup(group);
    Q_EMIT changed(group, {key});
}

// --- getters ------------------------------------------------------------

#define RAYE_STRING(name, group, key) \
    QString ShellSettings::name() const { return value(u"" group ""_s, u"" key ""_s).toString(); }
#define RAYE_BOOL(name, group, key) \
    bool ShellSettings::name() const { return value(u"" group ""_s, u"" key ""_s).toBool(); }
#define RAYE_LIST(name, group, key) \
    QStringList ShellSettings::name() const { return value(u"" group ""_s, u"" key ""_s).toStringList(); }

RAYE_STRING(look, "Appearance", "Look")
RAYE_BOOL(widgets, "Taskbar", "Widgets")
RAYE_BOOL(autoHide, "Taskbar", "AutoHide")
RAYE_STRING(position, "Taskbar", "Position")
RAYE_STRING(taskbarStyle, "Taskbar", "Style")
RAYE_STRING(taskbarLogo, "Taskbar", "Logo")
RAYE_BOOL(badges, "Taskbar", "Badges")
RAYE_BOOL(batteryPercent, "Taskbar", "BatteryPercent")
RAYE_BOOL(flashing, "Taskbar", "Flashing")
RAYE_BOOL(allDisplays, "Taskbar", "AllDisplays")
RAYE_STRING(multiDisplayApps, "Taskbar", "MultiDisplayApps")
RAYE_BOOL(shareWindow, "Taskbar", "ShareWindow")
RAYE_BOOL(showDesktopCorner, "Taskbar", "ShowDesktopCorner")
RAYE_STRING(smallButtons, "Taskbar", "SmallButtons")
RAYE_BOOL(recentSearches, "Taskbar", "RecentSearches")
RAYE_BOOL(endTask, "Taskbar", "EndTask")
RAYE_LIST(taskbarPinned, "Taskbar", "Pinned")
RAYE_LIST(taskbarAppsOrder, "Taskbar", "AppsOrder")
RAYE_BOOL(trayHiddenMenu, "Tray", "HiddenMenu")
RAYE_LIST(trayShown, "Tray", "Shown")
RAYE_LIST(trayHidden, "Tray", "Hidden")
RAYE_STRING(startLayout, "Start", "Layout")
RAYE_STRING(startIconSize, "Start", "IconSize")
RAYE_STRING(startSize, "Start", "Size")
RAYE_LIST(startSections, "Start", "Sections")
RAYE_BOOL(startRecentApps, "Start", "RecentApps")
RAYE_BOOL(startMostUsed, "Start", "MostUsed")
RAYE_BOOL(startRecommended, "Start", "Recommended")
RAYE_LIST(startFolders, "Start", "Folders")
RAYE_STRING(startAllView, "Start", "AllView")
RAYE_LIST(startPinned, "Start", "Pinned")
RAYE_STRING(startPinnedFolders, "Start", "PinnedFolders")
RAYE_STRING(restartNeeded, "Start", "RestartNeeded")
RAYE_STRING(startTiles, "Start", "Tiles")
RAYE_STRING(startTileColumns, "Start", "TileColumns")
RAYE_BOOL(clockShowSeconds, "Clock", "ShowSeconds")
RAYE_BOOL(clockShowDate, "Clock", "ShowDate")
RAYE_STRING(clockUse24h, "Clock", "Use24h")
RAYE_STRING(clockDateFormat, "Clock", "DateFormat")
RAYE_STRING(clockLines, "Clock", "Lines")
RAYE_LIST(quickSettingsTiles, "QuickSettings", "Tiles")
RAYE_BOOL(lockBadges, "Notifications", "LockBadges")
RAYE_BOOL(volumeChime, "Sound", "VolumeChime")

#undef RAYE_STRING
#undef RAYE_BOOL
#undef RAYE_LIST

bool ShellSettings::windows10() const
{
    return RayeLook::base(look()) == u"windows10"_s;
}

bool ShellSettings::windows7() const
{
    return RayeLook::base(look()) == u"windows7"_s;
}

bool ShellSettings::retro() const
{
    return RayeLook::base(look()) == u"retro"_s;
}

bool ShellSettings::classic() const
{
    return windows7() || retro();
}

// AlignIcons says left or center, in either look; "auto" follows the
// look (at the left edge in every one but the Windows 11 look)
QString ShellSettings::alignment() const
{
    const QString own = value(u"Taskbar"_s, u"AlignIcons"_s).toString();
    if (own == u"center"_s || own == u"left"_s)
        return own;
    if (windows10() || classic())
        return u"left"_s;
    return value(u"Taskbar"_s, u"Alignment"_s).toString();
}

// Every item once: one the file leaves out goes back to its usual place,
// so a bar can never lose an item.
QString ShellSettings::startStyle() const
{
    const QString style = value(u"Start"_s, u"Style"_s).toString();
    if (style != u"auto"_s)
        return style;
    return windows10() ? u"tiles"_s : classic() ? u"columns"_s : u"grid"_s;
}

QStringList ShellSettings::taskbarOrder() const
{
    const QStringList usual = defaultValue(u"Taskbar"_s, u"Order"_s).toStringList();
    QStringList order = value(u"Taskbar"_s, u"Order"_s).toStringList();
    for (int i = 0; i < usual.size(); ++i) {
        if (!order.contains(usual[i]))
            order.insert(i == 0 ? 0 : order.indexOf(usual[i - 1]) + 1, usual[i]);
    }
    return order;
}

int ShellSettings::iconSize() const
{
    return value(u"Taskbar"_s, u"IconSize"_s).toInt();
}

// The Windows 7 and retro looks have their search box in Start, no Task view
// button, no bell and no focus timer; someone who chose one of them keeps it.
bool ShellSettings::offInClassic(const QString &key, const QString &group) const
{
    if (!classic())
        return false;
    const QString own = m_config->group(group).readEntry(key, QString()).trimmed();
    return own.isEmpty() || own == u"auto"_s;
}

QString ShellSettings::searchMode() const
{
    return offInClassic(u"Search"_s) ? u"hidden"_s : value(u"Taskbar"_s, u"Search"_s).toString();
}

bool ShellSettings::taskView() const
{
    return !offInClassic(u"TaskView"_s) && value(u"Taskbar"_s, u"TaskView"_s).toBool();
}

bool ShellSettings::bell() const
{
    return !offInClassic(u"Bell"_s) && value(u"Taskbar"_s, u"Bell"_s).toBool();
}

bool ShellSettings::focusTimer() const
{
    return !offInClassic(u"FocusTimer"_s, u"Clock"_s) && value(u"Clock"_s, u"FocusTimer"_s).toBool();
}

// The retro look names the open windows; someone who chose keeps the choice.
QString ShellSettings::combine() const
{
    const QString own = m_config->group(u"Taskbar"_s).readEntry("Combine", QString()).trimmed();
    if (retro() && (own.isEmpty() || own == u"auto"_s))
        return u"never"_s;
    return value(u"Taskbar"_s, u"Combine"_s).toString();
}

int ShellSettings::barHeight() const
{
    // a height someone chose holds in every look; "auto", or no key at
    // all, is the look's own
    bool chosen = false;
    m_config->group(u"Taskbar"_s).readEntry("BarHeight", QString()).trimmed().toInt(&chosen);
    if (!chosen && (windows10() || classic()))
        return BarHeight10;
    return value(u"Taskbar"_s, u"BarHeight"_s).toInt();
}

int ShellSettings::toastSeconds() const
{
    return value(u"Notifications"_s, u"ToastSeconds"_s).toInt();
}

QDateTime ShellSettings::focusUntil() const
{
    return value(u"Focus"_s, u"Until"_s).toDateTime();
}

QStringList ShellSettings::searchRecent() const
{
    if (!recentSearches())
        return {};
    return value(u"Search"_s, u"Recent"_s).toStringList();
}

// --- what the shell writes -------------------------------------------------

void ShellSettings::setTaskbarPinned(const QStringList &ids)
{
    const Key *k = find(u"Taskbar"_s, u"Pinned"_s);
    write(u"Taskbar"_s, u"Pinned"_s, check(*k, {}, ids));
}

void ShellSettings::setTaskbarApps(const QStringList &pinned, const QStringList &order)
{
    const QStringList pins = check(*find(u"Taskbar"_s, u"Pinned"_s), {}, pinned).toStringList();
    const QStringList apps = check(*find(u"Taskbar"_s, u"AppsOrder"_s), {}, order).toStringList();
    QStringList written;
    KConfigGroup g = m_config->group(u"Taskbar"_s);
    if (pins != taskbarPinned()) {
        g.writeEntry("Pinned", pins, KConfig::Notify);
        written << u"Pinned"_s;
    }
    if (apps != taskbarAppsOrder()) {
        g.writeEntry("AppsOrder", apps, KConfig::Notify);
        written << u"AppsOrder"_s;
    }
    if (written.isEmpty())
        return;
    m_config->sync();
    notifyGroup(u"Taskbar"_s);
    Q_EMIT changed(u"Taskbar"_s, written);
}

void ShellSettings::setStartPinned(const QStringList &ids)
{
    const Key *k = find(u"Start"_s, u"Pinned"_s);
    write(u"Start"_s, u"Pinned"_s, check(*k, {}, ids));
}

void ShellSettings::setStartAllView(const QString &view)
{
    const Key *k = find(u"Start"_s, u"AllView"_s);
    write(u"Start"_s, u"AllView"_s, check(*k, view, {}));
}

void ShellSettings::setStartPinnedFolders(const QString &folders)
{
    write(u"Start"_s, u"PinnedFolders"_s, folders);
}

void ShellSettings::setStartTiles(const QString &tiles)
{
    write(u"Start"_s, u"Tiles"_s, tiles);
}

void ShellSettings::setStartTileColumns(const QString &columns)
{
    const Key *k = find(u"Start"_s, u"TileColumns"_s);
    write(u"Start"_s, u"TileColumns"_s, check(*k, columns, {}));
}

void ShellSettings::setFocusUntil(const QDateTime &until)
{
    write(u"Focus"_s, u"Until"_s, until.isValid() ? until.toString(Qt::ISODate) : QString());
}

void ShellSettings::setQuickSettingsTiles(const QStringList &tiles)
{
    const Key *k = find(u"QuickSettings"_s, u"Tiles"_s);
    write(u"QuickSettings"_s, u"Tiles"_s, check(*k, {}, tiles));
}

void ShellSettings::addRecentSearch(const QString &text)
{
    const QString t = text.trimmed().left(MaxSearchLength);
    if (t.isEmpty() || !recentSearches())
        return;
    QStringList list = searchRecent();
    list.removeAll(t);
    list.prepend(t);
    while (list.size() > MaxRecentSearches)
        list.removeLast();
    write(u"Search"_s, u"Recent"_s, list);
}

void ShellSettings::removeRecentSearch(const QString &text)
{
    QStringList list = value(u"Search"_s, u"Recent"_s).toStringList();
    if (list.removeAll(text.trimmed()) > 0)
        write(u"Search"_s, u"Recent"_s, list);
}

void ShellSettings::clearRecentSearches()
{
    write(u"Search"_s, u"Recent"_s, QStringList());
}

namespace
{
// only files on this computer, as file: URLs; nothing else is a pin
QStringList checkPins(const QStringList &urls)
{
    QStringList out;
    for (const QString &u : urls) {
        const QUrl url = u.startsWith(u'/') ? QUrl::fromLocalFile(u) : QUrl(u, QUrl::StrictMode);
        if (url.isValid() && url.isLocalFile() && !url.toLocalFile().isEmpty()) {
            const QString s = url.toString(QUrl::FullyEncoded);
            if (!out.contains(s))
                out << s;
        }
    }
    return out;
}
} // namespace

QStringList ShellSettings::jumpListPins(const QString &desktopId) const
{
    if (!isDesktopId(desktopId))
        return {};
    return checkPins(m_config->group(u"JumpLists"_s).readEntry(desktopId, QStringList()));
}

void ShellSettings::setJumpListPins(const QString &desktopId, const QStringList &urls)
{
    if (!isDesktopId(desktopId))
        return;
    KConfigGroup g = m_config->group(u"JumpLists"_s);
    const QStringList pins = checkPins(urls);
    if (pins.isEmpty())
        g.deleteEntry(desktopId, KConfig::Notify);
    else
        g.writeEntry(desktopId, pins, KConfig::Notify);
    m_config->sync();
    Q_EMIT jumpListsChanged();
    Q_EMIT changed(u"JumpLists"_s, {desktopId});
}
