// SPDX-License-Identifier: GPL-3.0-or-later

#include "taskbarorder.h"

#include "shellsettings.h"

#include <algorithm>

using namespace Qt::StringLiterals;

namespace
{
// places kept for apps that are neither pinned nor open
constexpr int RememberedApps = 50;
constexpr int RememberedWindows = 200;

QStringList keysOf(const QStringList &desktopIds)
{
    QStringList out;
    for (const QString &id : desktopIds)
        out << TaskbarOrderLogic::key(id);
    out.removeDuplicates();
    return out;
}

QStringList only(const QStringList &list, const QStringList &wanted)
{
    QStringList out;
    std::copy_if(list.begin(), list.end(), std::back_inserter(out), [&](const QString &s) { return wanted.contains(s); });
    return out;
}
}

QString TaskbarOrderLogic::key(const QString &desktopId)
{
    const QString id = desktopId.toLower();
    return id.size() > 8 && id.endsWith(u".desktop"_s) ? id.chopped(8) : id;
}

QStringList TaskbarOrderLogic::withPins(const QStringList &order, const QStringList &pins)
{
    QStringList out = order;
    const QStringList known = only(pins, order);
    int next = 0;
    for (QString &key : out) {
        if (known.contains(key))
            key = known.at(next++);
    }
    for (int i = 0; i < pins.size(); ++i) {
        if (out.contains(pins.at(i)))
            continue;
        if (i > 0) {
            out.insert(out.indexOf(pins.at(i - 1)) + 1, pins.at(i));
            continue;
        }
        const auto first = std::find_if(out.cbegin(), out.cend(), [&](const QString &key) { return pins.contains(key); });
        out.insert(first == out.cend() ? 0 : first - out.cbegin(), pins.at(i));
    }
    return out;
}

QStringList TaskbarOrderLogic::moved(const QStringList &order, const QString &key, const QString &other, bool after)
{
    if (key == other || !order.contains(key) || !order.contains(other))
        return order;
    QStringList out = order;
    out.removeAll(key);
    out.insert(out.indexOf(other) + (after ? 1 : 0), key);
    return out;
}

QStringList TaskbarOrderLogic::arranged(const QStringList &ids, const QStringList &order)
{
    QStringList out = ids;
    const auto place = [&](const QString &id) {
        const qsizetype at = order.indexOf(key(id));
        return at < 0 ? order.size() : at;
    };
    std::stable_sort(out.begin(), out.end(), [&](const QString &a, const QString &b) { return place(a) < place(b); });
    return out;
}

TaskbarOrder *TaskbarOrder::of(ShellSettings *settings)
{
    if (!settings)
        return nullptr;
    auto *order = settings->findChild<TaskbarOrder *>(Qt::FindDirectChildrenOnly);
    return order ? order : new TaskbarOrder(settings);
}

TaskbarOrder::TaskbarOrder(ShellSettings *settings)
    : QObject(settings)
    , m_settings(settings)
{
    read();
    connect(settings, &ShellSettings::taskbarChanged, this, &TaskbarOrder::read);
}

QStringList TaskbarOrder::order() const
{
    return m_order;
}

void TaskbarOrder::read()
{
    if (m_saving)
        return;
    const QStringList before = m_order;
    const QStringList saved = m_settings->taskbarAppsOrder();
    if (saved != m_saved) {
        m_saved = saved;
        QStringList order = saved;
        for (const QString &key : std::as_const(m_order)) {
            if (!order.contains(key))
                order << key;
        }
        m_order = order;
    }

    const QStringList ids = m_settings->taskbarPinned();
    const QStringList pins = keysOf(ids);
    // An open app pinned from Start or its own menu keeps its place on the
    // bar, though it comes last in Pinned.
    QStringList stayed;
    for (const QString &key : pins) {
        if (m_pins.isEmpty() || m_pins.contains(key) || !m_order.contains(key))
            stayed << key;
    }
    const bool unpinned = changePins(pins);
    m_order = TaskbarOrderLogic::withPins(m_order, stayed);
    if (unpinned || stayed.size() != pins.size())
        save(TaskbarOrderLogic::arranged(ids, m_order));
    if (m_order != before)
        Q_EMIT changed();
}

void TaskbarOrder::setShown(const QObject *bar, const QStringList &keys)
{
    if (!m_shown.contains(bar)) {
        connect(bar, &QObject::destroyed, this, [this, bar] {
            m_shown.remove(bar);
        });
    }
    m_shown.insert(bar, QSet<QString>(keys.begin(), keys.end()));
    m_order.removeIf([this](const QString &key) {
        if (inUse(key) || (m_saved.contains(key) && !m_unpinned.contains(key)))
            return false;
        m_unpinned.remove(key);
        return true;
    });
    for (const QString &key : keys) {
        if (!key.isEmpty() && !m_order.contains(key))
            m_order << key;
    }
}

bool TaskbarOrder::inUse(const QString &key) const
{
    return m_pins.contains(key)
        || std::any_of(m_shown.cbegin(), m_shown.cend(), [&](const QSet<QString> &shown) { return shown.contains(key); });
}

bool TaskbarOrder::changePins(const QStringList &pins)
{
    const QStringList before = m_pins;
    m_pins = pins;
    bool unpinned = false;
    for (const QString &key : before) {
        if (pins.contains(key))
            continue;
        unpinned = true;
        if (inUse(key))
            m_unpinned.insert(key);
        else
            m_order.removeAll(key);
    }
    m_unpinned.subtract(QSet<QString>(pins.begin(), pins.end()));
    return unpinned;
}

void TaskbarOrder::move(const QString &key, const QString &other, bool after)
{
    const QStringList order = TaskbarOrderLogic::moved(m_order, key, other, after);
    if (order == m_order)
        return;
    m_order = order;
    m_unpinned.remove(key);
    save(TaskbarOrderLogic::arranged(m_settings->taskbarPinned(), m_order));
    Q_EMIT changed();
}

void TaskbarOrder::setPinned(const QStringList &desktopIds)
{
    const QStringList before = m_order;
    changePins(keysOf(desktopIds));
    for (const QString &key : std::as_const(m_pins)) {
        if (!m_order.contains(key))
            m_order << key;
    }
    save(TaskbarOrderLogic::arranged(desktopIds, m_order));
    if (m_order != before)
        Q_EMIT changed();
}

void TaskbarOrder::save(const QStringList &pinned)
{
    QStringList kept;
    int remembered = 0;
    for (const QString &key : std::as_const(m_order)) {
        if (inUse(key) || ++remembered <= RememberedApps)
            kept << key;
    }
    m_order = kept;
    // in its place while it is open, not kept for the next time
    kept.removeIf([this](const QString &key) {
        return m_unpinned.contains(key);
    });
    m_pins = keysOf(pinned);
    m_saving = true;
    m_settings->setTaskbarApps(pinned, kept);
    m_saving = false;
    m_saved = m_settings->taskbarAppsOrder();
}

int TaskbarOrder::windowRank(const QString &windowId) const
{
    const qsizetype at = windowId.isEmpty() ? -1 : m_windows.indexOf(windowId);
    return at < 0 ? RememberedWindows : int(at);
}

void TaskbarOrder::setWindows(const QStringList &windowIds)
{
    m_windows.removeIf([&](const QString &id) { return windowIds.contains(id); });
    m_windows += windowIds;
    if (m_windows.size() > RememberedWindows)
        m_windows = m_windows.last(RememberedWindows);
    Q_EMIT changed();
}
