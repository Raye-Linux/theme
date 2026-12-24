// SPDX-License-Identifier: GPL-3.0-or-later

#include "taskbarmodel.h"

#include "taskbarorder.h"

#include <QUrl>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace
{
// "applications:x.desktop" or a desktop file's address, as Pinned has it;
// empty for anything else
QString desktopId(const QUrl &launcher)
{
    const QString path = launcher.path();
    const QString id = path.section(u'/', -1);
    const bool known = launcher.scheme() == u"applications"_s || launcher.scheme() == u"file"_s || launcher.scheme().isEmpty();
    return known && ShellSettings::isDesktopId(id) ? id : QString();
}
}

TaskbarModel::TaskbarModel(QObject *parent)
    : QAbstractListModel(parent)
{
    connect(this, &QAbstractItemModel::rowsInserted, this, &TaskbarModel::countChanged);
    connect(this, &QAbstractItemModel::rowsRemoved, this, &TaskbarModel::countChanged);
    connect(this, &QAbstractItemModel::modelReset, this, &TaskbarModel::countChanged);
}

QAbstractItemModel *TaskbarModel::sourceModel() const
{
    return m_source;
}

void TaskbarModel::setSourceModel(QAbstractItemModel *model)
{
    if (m_source == model)
        return;
    if (m_source)
        disconnect(m_source, nullptr, this, nullptr);
    m_source = model;
    if (model) {
        connect(model, &QAbstractItemModel::rowsInserted, this, [this](const QModelIndex &parent, int first, int last) {
            if (!parent.isValid())
                insertRows(first, last);
        });
        connect(model, &QAbstractItemModel::rowsAboutToBeRemoved, this, [this](const QModelIndex &parent, int first, int last) {
            if (!parent.isValid())
                dropRows(first, last);
        });
        connect(model, &QAbstractItemModel::dataChanged, this, &TaskbarModel::refresh);
        connect(model, &QAbstractItemModel::rowsMoved, this, &TaskbarModel::arrange);
        connect(model, &QAbstractItemModel::layoutChanged, this, &TaskbarModel::arrange);
        connect(model, &QAbstractItemModel::modelReset, this, &TaskbarModel::rebuild);
        connect(model, &QObject::destroyed, this, &TaskbarModel::rebuild);
    }
    rebuild();
    Q_EMIT sourceModelChanged();
}

ShellSettings *TaskbarModel::settings() const
{
    return m_settings;
}

void TaskbarModel::setSettings(ShellSettings *settings)
{
    if (m_settings == settings)
        return;
    if (m_order)
        disconnect(m_order, nullptr, this, nullptr);
    m_settings = settings;
    m_order = TaskbarOrder::of(settings);
    if (m_order)
        connect(m_order, &TaskbarOrder::changed, this, &TaskbarModel::arrange);
    rebuild();
    Q_EMIT settingsChanged();
}

int TaskbarModel::count() const
{
    return int(m_rows.size());
}

int TaskbarModel::sourceRow(int row) const
{
    return row < 0 || row >= m_rows.size() ? -1 : m_rows.at(row).source.row();
}

int TaskbarModel::move(int from, int to)
{
    if (!m_order || from < 0 || to < 0 || from >= m_rows.size() || to >= m_rows.size() || from == to)
        return from;
    const Row moved = m_rows.at(from);
    const Row target = m_rows.at(to);
    if (moved.key == target.key) {
        QStringList windows;
        for (int i = 0; i < m_rows.size(); ++i) {
            if (i != from && m_rows.at(i).key == moved.key)
                windows << m_rows.at(i).window;
        }
        windows.insert(windows.indexOf(target.window) + (to > from ? 1 : 0), moved.window);
        m_order->setWindows(windows);
    } else {
        m_order->move(moved.key, target.key, to > from);
    }
    return find(moved.source);
}

void TaskbarModel::setPinned(const QStringList &desktopIds)
{
    if (m_order)
        m_order->setPinned(desktopIds);
}

int TaskbarModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant TaskbarModel::data(const QModelIndex &index, int role) const
{
    if (!m_source || !index.isValid() || index.row() >= m_rows.size())
        return {};
    return m_source->data(m_rows.at(index.row()).source, role);
}

QHash<int, QByteArray> TaskbarModel::roleNames() const
{
    return m_source ? m_source->roleNames() : QAbstractListModel::roleNames();
}

// The pin a window stands on, by the tasks model's own matching: a window
// may name another file than the one that was pinned.
QString TaskbarModel::pinOf(const QModelIndex &source) const
{
    if (m_hasPinRole < 0 || !source.data(m_hasPinRole).toBool())
        return {};
    int at = -1;
    const QUrl url = source.data(m_urlRole).toUrl();
    if (m_source->metaObject()->indexOfMethod("launcherPosition(QUrl)") < 0
        || !QMetaObject::invokeMethod(m_source, "launcherPosition", Q_RETURN_ARG(int, at), Q_ARG(QUrl, url)))
        return {};
    const QStringList pins = m_source->property("launcherList").toStringList();
    return at < 0 || at >= pins.size() ? QString() : desktopId(QUrl(pins.at(at)));
}

TaskbarModel::Row TaskbarModel::rowFor(const QModelIndex &source) const
{
    QString id = pinOf(source);
    if (id.isEmpty() && m_urlRole >= 0)
        id = desktopId(source.data(m_urlRole).toUrl());
    if (id.isEmpty() && m_appRole >= 0)
        id = source.data(m_appRole).toString();
    const QVariantList windows = m_windowRole < 0 ? QVariantList() : source.data(m_windowRole).toList();
    return {source, TaskbarOrderLogic::key(id), windows.isEmpty() ? QString() : windows.first().toString()};
}

bool TaskbarModel::before(const Row &a, const Row &b, const QStringList &order) const
{
    if (a.key != b.key) {
        const qsizetype placeA = order.indexOf(a.key);
        const qsizetype placeB = order.indexOf(b.key);
        // a window with no name yet goes last
        if (placeA != placeB)
            return placeB < 0 || (placeA >= 0 && placeA < placeB);
    } else if (m_order) {
        const int rankA = m_order->windowRank(a.window);
        const int rankB = m_order->windowRank(b.window);
        if (rankA != rankB)
            return rankA < rankB;
    }
    return a.source.row() < b.source.row();
}

QStringList TaskbarModel::keys() const
{
    QStringList out;
    for (const Row &row : m_rows)
        out << row.key;
    return out;
}

int TaskbarModel::find(const QModelIndex &source) const
{
    for (int i = 0; i < m_rows.size(); ++i) {
        if (m_rows.at(i).source == source)
            return i;
    }
    return -1;
}

void TaskbarModel::rebuild()
{
    beginResetModel();
    m_rows.clear();
    const QHash<int, QByteArray> names = m_source ? m_source->roleNames() : QHash<int, QByteArray>();
    m_urlRole = names.key("LauncherUrlWithoutIcon", -1);
    m_appRole = names.key("AppId", -1);
    m_hasPinRole = names.key("HasLauncher", -1);
    m_windowRole = names.key("WinIdList", -1);
    for (int i = 0; m_source && i < m_source->rowCount(); ++i)
        m_rows << rowFor(m_source->index(i, 0));
    if (m_order) {
        m_order->setShown(this, keys());
        const QStringList order = m_order->order();
        std::stable_sort(m_rows.begin(), m_rows.end(), [&](const Row &a, const Row &b) { return before(a, b, order); });
    }
    endResetModel();
}

// Buttons move one by one to where they belong, so the row can slide them.
void TaskbarModel::arrange()
{
    if (!m_order)
        return;
    const QStringList order = m_order->order();
    QList<Row> wanted = m_rows;
    std::stable_sort(wanted.begin(), wanted.end(), [&](const Row &a, const Row &b) { return before(a, b, order); });
    for (int i = 0; i < wanted.size(); ++i) {
        if (m_rows.at(i).source == wanted.at(i).source)
            continue;
        int from = find(wanted.at(i).source);
        int to = i;
        // one button dragged towards the end: it moves, not all it passed
        if (from == i + 1) {
            const QPersistentModelIndex passed = m_rows.at(i).source;
            const auto at = std::find_if(wanted.cbegin(), wanted.cend(), [&](const Row &row) { return row.source == passed; });
            from = i;
            to = int(at - wanted.cbegin());
        }
        beginMoveRows({}, from, from, {}, to > from ? to + 1 : to);
        m_rows.move(from, to);
        endMoveRows();
    }
}

void TaskbarModel::insertRows(int first, int last)
{
    QList<Row> added;
    // the tasks model gives its role names with the first row
    if (m_urlRole < 0 && m_appRole < 0) {
        rebuild();
        return;
    }
    for (int i = first; i <= last; ++i)
        added << rowFor(m_source->index(i, 0));
    if (m_order) {
        QStringList shown = keys();
        for (const Row &row : std::as_const(added))
            shown << row.key;
        m_order->setShown(this, shown);
    }
    const QStringList order = m_order ? m_order->order() : QStringList();
    for (const Row &row : std::as_const(added)) {
        const auto place = std::find_if(m_rows.cbegin(), m_rows.cend(), [&](const Row &other) { return before(row, other, order); });
        const int at = int(place - m_rows.cbegin());
        beginInsertRows({}, at, at);
        m_rows.insert(at, row);
        endInsertRows();
    }
}

void TaskbarModel::dropRows(int first, int last)
{
    for (int i = int(m_rows.size()) - 1; i >= 0; --i) {
        const int row = m_rows.at(i).source.row();
        if (row < first || row > last)
            continue;
        beginRemoveRows({}, i, i);
        m_rows.removeAt(i);
        endRemoveRows();
    }
    if (m_order)
        m_order->setShown(this, keys());
}

void TaskbarModel::refresh(const QModelIndex &topLeft, const QModelIndex &bottomRight, const QList<int> &roles)
{
    if (!topLeft.isValid() || topLeft.parent().isValid())
        return;
    bool renamed = false;
    for (int i = 0; i < m_rows.size(); ++i) {
        const int source = m_rows.at(i).source.row();
        if (source < topLeft.row() || source > bottomRight.row())
            continue;
        if (roles.isEmpty() || roles.contains(m_urlRole) || roles.contains(m_appRole) || roles.contains(m_hasPinRole)
            || roles.contains(m_windowRole)) {
            const Row now = rowFor(m_rows.at(i).source);
            renamed = renamed || now.key != m_rows.at(i).key;
            m_rows[i] = now;
        }
        Q_EMIT dataChanged(index(i), index(i), roles);
    }
    if (renamed && m_order) {
        m_order->setShown(this, keys());
        arrange();
    }
}
