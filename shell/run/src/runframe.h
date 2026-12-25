// The window frame of the looks that have one (Glass and Retro), around the
// Run box: the box stands on a layer of its own, where KWin draws no frame,
// so it paints the same one with the decoration's own functions.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QColor>
#include <QFont>
#include <QIcon>
#include <QQuickPaintedItem>
#include <QtQml/qqmlregistration.h>

class RunFrame : public QQuickPaintedItem
{
    Q_OBJECT
    QML_ELEMENT
    // "windows7", "retro", or anything else for no frame
    Q_PROPERTY(QString look READ look WRITE setLook NOTIFY changed)
    Q_PROPERTY(bool night MEMBER m_night NOTIFY changed)
    Q_PROPERTY(bool active MEMBER m_active NOTIFY changed)
    Q_PROPERTY(QString title MEMBER m_title NOTIFY changed)
    Q_PROPERTY(QFont font MEMBER m_font NOTIFY changed)
    Q_PROPERTY(qreal radius MEMBER m_radius NOTIFY changed)
    // the room for the shadow around the frame
    Q_PROPERTY(qreal shadowMargin MEMBER m_shadowMargin NOTIFY changed)
    Q_PROPERTY(bool closeHovered MEMBER m_closeHovered NOTIFY changed)
    Q_PROPERTY(bool closePressed MEMBER m_closePressed NOTIFY changed)

    Q_PROPERTY(bool framed READ framed NOTIFY changed)
    // what the frame takes from the window: the sides, and the title bar
    Q_PROPERTY(qreal side READ side NOTIFY changed)
    Q_PROPERTY(qreal bar READ bar NOTIFY changed)
    // where the close button is, in this item
    Q_PROPERTY(QRectF closeRect READ closeRect NOTIFY changed)

public:
    explicit RunFrame(QQuickItem *parent = nullptr);

    QString look() const;
    void setLook(const QString &look);
    bool framed() const;
    qreal side() const;
    qreal bar() const;
    QRectF closeRect() const;

    void paint(QPainter *painter) override;

Q_SIGNALS:
    void changed();

protected:
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData &value) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    enum class Kind { None, Glass, Retro };

    QRectF frameRect() const;
    QRectF clientRect() const;
    qreal scale() const;
    void readEffects();
    void blur();
    void paintShadow(QPainter *painter) const;
    void paintTitle(QPainter *painter) const;
    void paintClose(QPainter *painter) const;

    Kind m_kind = Kind::None;
    QString m_look;
    bool m_night = false;
    bool m_active = true;
    // no blur, or transparency effects off: the frame in solid colors
    bool m_plain = true;
    bool m_blurred = false;
    QString m_title;
    QFont m_font;
    qreal m_radius = 8;
    qreal m_shadowMargin = 0;
    bool m_closeHovered = false;
    bool m_closePressed = false;
    QIcon m_icon;
};
