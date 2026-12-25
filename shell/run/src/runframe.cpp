// SPDX-License-Identifier: GPL-3.0-or-later

#include "runframe.h"

#include "rayeglass.h"
#include "rayeretro.h"

#include <KConfigGroup>
#include <KSharedConfig>
#include <KWindowEffects>

#include <QEvent>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QPainter>
#include <QPalette>
#include <QQuickWindow>

#include <cmath>

namespace
{
// the window icon in a title bar, as in rayedecorationmetrics.h
constexpr qreal IconSize = 16;
constexpr qreal IconMargin = 12;
constexpr qreal TitleGap = 8;
constexpr qreal ShadowOpacity = 0.30;
}

RunFrame::RunFrame(QQuickItem *parent)
    : QQuickPaintedItem(parent)
    , m_icon(QIcon::fromTheme(QStringLiteral("system-run")))
{
    connect(this, &RunFrame::changed, this, [this] {
        update();
        blur();
    });
}

QString RunFrame::look() const
{
    return m_look;
}

void RunFrame::setLook(const QString &look)
{
    if (m_look == look)
        return;
    m_look = look;
    m_kind = look == QLatin1String("windows7") ? Kind::Glass : look == QLatin1String("retro") ? Kind::Retro : Kind::None;
    readEffects();
    Q_EMIT changed();
}

bool RunFrame::framed() const
{
    return m_kind != Kind::None;
}

qreal RunFrame::side() const
{
    return m_kind == Kind::Glass ? Raye::Glass::FrameWidth : m_kind == Kind::Retro ? Raye::Retro::FrameWidth : 0;
}

qreal RunFrame::bar() const
{
    return m_kind == Kind::Glass ? Raye::Glass::TitleBarHeight : m_kind == Kind::Retro ? Raye::Retro::TitleBarHeight : 0;
}

qreal RunFrame::scale() const
{
    return window() ? window()->effectiveDevicePixelRatio() : 1.0;
}

QRectF RunFrame::frameRect() const
{
    return boundingRect().adjusted(m_shadowMargin, m_shadowMargin, -m_shadowMargin, -m_shadowMargin);
}

QRectF RunFrame::clientRect() const
{
    return frameRect().adjusted(side(), bar(), -side(), -side());
}

QRectF RunFrame::closeRect() const
{
    using namespace Raye;
    const QRectF frame = frameRect();
    if (m_kind == Kind::Glass) {
        // under the two lines of the frame, like the buttons of every window
        return QRectF(frame.right() - Glass::ButtonsRightMargin - Glass::CloseButtonWidth, frame.top() + 2 * Glass::hairline(scale()),
                      Glass::CloseButtonWidth, Glass::ButtonHeight);
    }
    if (m_kind == Kind::Retro) {
        const qreal down = std::floor((Retro::TitleBarHeight - Retro::ButtonSize) / 2.0);
        return QRectF(frame.right() - Retro::ButtonsMargin - Retro::ButtonSize, frame.top() + down, Retro::ButtonSize, Retro::ButtonSize);
    }
    return QRectF();
}

void RunFrame::readEffects()
{
    if (m_kind != Kind::Glass)
        return;
    const auto config = KSharedConfig::openConfig(QStringLiteral("kdeglobals"));
    m_plain = !config->group(QStringLiteral("Raye")).readEntry("TransparencyEffects", true)
        || !KWindowEffects::isEffectAvailable(KWindowEffects::BlurBehind);
}

// KWin blurs what is behind the glass: the frame without the window.
void RunFrame::blur()
{
    const bool wanted = m_kind == Kind::Glass && !m_plain;
    if (!window() || !window()->isVisible() || (!wanted && !m_blurred))
        return;
    QRegion region;
    if (wanted) {
        const QPointF at = mapToScene(QPointF());
        region = QRegion(Raye::Glass::frameShape(frameRect().translated(at), QRectF(), m_radius).toFillPolygon().toPolygon());
        region -= QRegion(clientRect().translated(at).toAlignedRect());
    }
    KWindowEffects::enableBlurBehind(window(), wanted, region);
    m_blurred = wanted;
}

void RunFrame::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickPaintedItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size())
        Q_EMIT changed();
}

void RunFrame::itemChange(ItemChange change, const ItemChangeData &value)
{
    if (change == ItemSceneChange && value.window)
        value.window->installEventFilter(this);
    if (change == ItemDevicePixelRatioHasChanged)
        Q_EMIT changed();
    QQuickPaintedItem::itemChange(change, value);
}

bool RunFrame::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == window() && event->type() == QEvent::Expose)
        blur();
    return QQuickPaintedItem::eventFilter(watched, event);
}

void RunFrame::paint(QPainter *painter)
{
    using namespace Raye;
    if (m_kind == Kind::None)
        return;
    paintShadow(painter);
    if (m_kind == Kind::Glass) {
        const QColor accent = QGuiApplication::palette().color(QPalette::Active, QPalette::Highlight);
        Glass::paintFrame(painter, frameRect(), clientRect(), m_radius, Glass::specFor(m_night, m_active, m_plain, accent), scale());
    } else {
        Retro::paintFrame(painter, frameRect(), clientRect(), bar(), m_radius, m_radius, Retro::specFor(m_night, m_active), Glass::hairline(scale()));
    }
    paintTitle(painter);
    paintClose(painter);
}

// A soft shadow outside the frame only: glass shows what is behind it.
void RunFrame::paintShadow(QPainter *painter) const
{
    const int reach = qRound(m_shadowMargin);
    if (reach <= 0)
        return;
    const QRectF frame = frameRect();
    QPainterPath outside;
    outside.addRect(boundingRect());
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setClipPath(outside.subtracted(m_kind == Kind::Glass ? Raye::Glass::frameShape(frame, QRectF(), m_radius)
                                                                  : Raye::Retro::frameShape(frame, m_radius, m_radius)));
    painter->setPen(Qt::NoPen);
    // rings that add up to a curve, lighter the farther they are
    for (int ring = reach; ring > 0; --ring) {
        painter->setBrush(QColor::fromRgbF(0, 0, 0, 2 * ShadowOpacity * (reach - ring + 0.5) / (reach * reach)));
        painter->drawRoundedRect(frame.adjusted(-ring, -ring, ring, ring), m_radius + ring, m_radius + ring);
    }
    painter->restore();
}

void RunFrame::paintTitle(QPainter *painter) const
{
    using namespace Raye;
    const QRectF frame = frameRect();
    m_icon.paint(painter, QRectF(frame.left() + IconMargin, frame.top() + (bar() - IconSize) / 2, IconSize, IconSize).toRect());

    const qreal left = frame.left() + IconMargin + IconSize + TitleGap;
    const QRectF place(left, frame.top(), closeRect().left() - TitleGap - left, bar());
    const QString text = QFontMetricsF(m_font).elidedText(m_title, Qt::ElideRight, place.width());
    const auto draw = [&](const QColor &color, qreal x, qreal y) {
        painter->setPen(color);
        painter->drawText(place.translated(x, y), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, text);
    };
    painter->setFont(m_font);
    if (m_kind == Kind::Glass) {
        for (int x = -1; x <= 1; ++x) {
            for (int y = -1; y <= 1; ++y) {
                if (x || y)
                    draw(Glass::captionGlow(m_night), x, y);
            }
        }
        draw(Glass::captionColor(m_night), 0, 0);
    } else {
        const Retro::Spec spec = Retro::specFor(m_night, m_active);
        draw(spec.captionShadow, 1, 1);
        draw(spec.caption, 0, 0);
    }
}

void RunFrame::paintClose(QPainter *painter) const
{
    using namespace Raye;
    const QRectF button = closeRect();
    QColor sign(Qt::white);
    if (m_kind == Kind::Glass) {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setClipPath(Glass::buttonsShape(button, Glass::ButtonsRadius), Qt::IntersectClip);
        Glass::paintButton(painter, button, true, m_closeHovered, m_closePressed, m_active, m_plain, m_night);
        painter->restore();
        Glass::paintButtonLines(painter, button, {}, Glass::ButtonsRadius, Glass::specFor(m_night, m_active, m_plain, QColor()), scale());
        const bool colored = m_closeHovered || m_closePressed || m_active;
        sign = Glass::buttonGlyph(true, m_plain && !m_night && !colored);
    } else {
        Retro::paintButton(painter, button, 1, true, m_closeHovered, m_closePressed, m_active, true, m_night);
    }
    Glass::paintSign(painter, Glass::signShape(Glass::Sign::Close, button, 1, scale()), sign, scale());
}
