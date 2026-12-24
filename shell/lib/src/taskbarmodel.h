// Plasma's tasks model in the order all the bars share (TaskbarOrder). The
// tasks model itself is never reordered: asked to line up with another bar
// it shows an app twice or drops one. This only says which of its rows
// comes where, so every button is there once, whatever the order.
//
//   TaskbarModel { settings: ShellSettings; sourceModel: tasksModel }
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QAbstractListModel>
#include <QPersistentModelIndex>
#include <QPointer>
#include <qqmlregistration.h>

#include "shellsettings.h"

class TaskbarOrder;

class TaskbarModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QAbstractItemModel *sourceModel READ sourceModel WRITE setSourceModel NOTIFY sourceModelChanged)
    Q_PROPERTY(ShellSettings *settings READ settings WRITE setSettings NOTIFY settingsChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    explicit TaskbarModel(QObject *parent = nullptr);

    QAbstractItemModel *sourceModel() const;
    void setSourceModel(QAbstractItemModel *model);
    ShellSettings *settings() const;
    void setSettings(ShellSettings *settings);
    int count() const;

    // the row of the tasks model a button stands for, -1 when there is none
    Q_INVOKABLE int sourceRow(int row) const;
    // a button dropped at another place, on every bar and in rayeshellrc;
    // returns where it is now
    Q_INVOKABLE int move(int from, int to);
    // the apps pinned from now on; they keep the places they have
    Q_INVOKABLE void setPinned(const QStringList &desktopIds);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

Q_SIGNALS:
    void sourceModelChanged();
    void settingsChanged();
    void countChanged();

private:
    struct Row {
        QPersistentModelIndex source;
        QString key;
        QString window;
    };

    Row rowFor(const QModelIndex &source) const;
    QString pinOf(const QModelIndex &source) const;
    bool before(const Row &a, const Row &b, const QStringList &order) const;
    QStringList keys() const;
    int find(const QModelIndex &source) const;
    void rebuild();
    void arrange();
    void insertRows(int first, int last);
    void dropRows(int first, int last);
    void refresh(const QModelIndex &topLeft, const QModelIndex &bottomRight, const QList<int> &roles);

    QPointer<QAbstractItemModel> m_source;
    QPointer<ShellSettings> m_settings;
    QPointer<TaskbarOrder> m_order;
    QList<Row> m_rows;
    int m_urlRole = -1;
    int m_appRole = -1;
    int m_hasPinRole = -1;
    int m_windowRole = -1;
};
