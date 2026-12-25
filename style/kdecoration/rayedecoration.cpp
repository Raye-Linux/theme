/*
 * SPDX-FileCopyrightText: 2014 Martin Gräßlin <mgraesslin@kde.org>
 * SPDX-FileCopyrightText: 2014 Hugo Pereira Da Costa <hugo.pereira@free.fr>
 * SPDX-FileCopyrightText: 2018 Vlad Zahorodnii <vlad.zahorodnii@kde.org>
 * SPDX-FileCopyrightText: 2021 Paul McAuley <kde@paulmcauley.com>
 *
 * SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
 */

#include "rayedecoration.h"

#include "rayesettingsprovider.h"

#include "rayebutton.h"

#include "rayeboxshadowrenderer.h"

#include <KDecoration3/DecorationButtonGroup>
#include <KDecoration3/DecorationShadow>
#include <KDecoration3/ScaleHelpers>

#include <KColorUtils>
#include <KConfigGroup>
#include <KIconLoader>
#include <KPluginFactory>
#include <KSharedConfig>

#include <KColorScheme>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QPainter>
#include <QPainterPath>
#include <QTextStream>
#include <QTimer>

#include <cmath>

K_PLUGIN_FACTORY_WITH_JSON(RayeDecoFactory, "raye.json", registerPlugin<Raye::Decoration>(); registerPlugin<Raye::Button>();)

namespace Raye
{
using KDecoration3::ColorGroup;
using KDecoration3::ColorRole;

//________________________________________________________________
static int g_sDecoCount = 0;
static int g_shadowSizeEnum = InternalSettings::ShadowLarge;
static int g_shadowStrength = 255;
static QColor g_shadowColor = Qt::black;
static bool g_shadowDark = true;
static qreal g_shadowRadius = 0;
static std::shared_ptr<KDecoration3::DecorationShadow> g_sShadow;
static std::shared_ptr<KDecoration3::DecorationShadow> g_sShadowInactive;

//* the shadow size setting scales the Raye shadow; Large is the spec's size
static qreal shadowSizeFactor(int size)
{
    switch (size) {
    case InternalSettings::ShadowNone:
        return 0;
    case InternalSettings::ShadowSmall:
        return 0.5;
    case InternalSettings::ShadowMedium:
        return 0.75;
    case InternalSettings::ShadowVeryLarge:
        return 1.25;
    case InternalSettings::ShadowLarge:
    default:
        return 1;
    }
}

//________________________________________________________________
Decoration::Decoration(QObject *parent, const QVariantList &args)
    : KDecoration3::Decoration(parent, args)
    , m_animation(new QVariantAnimation(this))
    , m_shadowAnimation(new QVariantAnimation(this))
{
    g_sDecoCount++;
}

//________________________________________________________________
Decoration::~Decoration()
{
    g_sDecoCount--;
    if (g_sDecoCount == 0) {
        // last deco destroyed, clean up shadows
        g_sShadow.reset();
        g_sShadowInactive.reset();
    }
}

//________________________________________________________________
void Decoration::setOpacity(qreal value)
{
    if (m_opacity == value) {
        return;
    }
    m_opacity = value;
    update();
}

//________________________________________________________________
QColor Decoration::titleBarColor() const
{
    if (flatLook()) {
        return Flat::color(SettingsProvider::self()->flat(), isDark(), window()->isActive(), window()->palette().color(QPalette::Active, QPalette::Highlight));
    }
    if (hideTitleBar()) {
        return window()->color(ColorGroup::Inactive, ColorRole::TitleBar);
    } else if (m_animation->state() == QAbstractAnimation::Running) {
        return KColorUtils::mix(window()->color(ColorGroup::Inactive, ColorRole::TitleBar),
                                window()->color(ColorGroup::Active, ColorRole::TitleBar),
                                m_opacity);
    } else {
        return window()->color(window()->isActive() ? ColorGroup::Active : ColorGroup::Inactive, ColorRole::TitleBar);
    }
}

//________________________________________________________________
bool Decoration::glassLook() const
{
    return SettingsProvider::self()->windows7();
}

//________________________________________________________________
bool Decoration::retroLook() const
{
    return SettingsProvider::self()->retro();
}

//________________________________________________________________
bool Decoration::flatLook() const
{
    return SettingsProvider::self()->flat().isValid();
}

//________________________________________________________________
bool Decoration::framed() const
{
    return glassLook() || retroLook() || flatLook();
}

//________________________________________________________________
bool Decoration::retroButtons() const
{
    return retroLook() && buttonStyle() == InternalSettings::ButtonsAuto;
}

//________________________________________________________________
bool Decoration::glassPlain() const
{
    return !SettingsProvider::self()->transparencyEffects() || !settings()->isAlphaChannelSupported();
}

//________________________________________________________________
qreal Decoration::glassRadius() const
{
    // one radius for the frame: square as soon as a side touches a screen edge
    const auto c(corners());
    return std::min(std::min(c.topLeft, c.topRight), std::min(c.bottomLeft, c.bottomRight));
}

//________________________________________________________________
void Decoration::updateBlurRegion()
{
    // KWin blurs what is behind the glass: the frame without the window
    if (!glassLook() || glassPlain()) {
        setBlurRegion(QRegion());
        return;
    }
    const QRectF frame(QPointF(0, 0), size());
    QRegion region(Glass::frameShape(frame, QRectF(), glassRadius()).toFillPolygon().toPolygon());
    if (!window()->isShaded()) {
        region -= QRegion(frame.adjusted(borderLeft(), borderTop(), -borderRight(), -borderBottom()).toAlignedRect());
    }
    setBlurRegion(region);
}

//________________________________________________________________
void Decoration::updateOpaque()
{
    // a maximized window hides what is behind it, except through glass
    setOpaque(window()->isMaximized() && !(glassLook() && !glassPlain()));
}

//________________________________________________________________
QColor Decoration::fontColor() const
{
    if (flatLook()) {
        return Flat::ink(titleBarColor());
    }
    if (m_animation->state() == QAbstractAnimation::Running) {
        return KColorUtils::mix(window()->color(ColorGroup::Inactive, ColorRole::Foreground),
                                window()->color(ColorGroup::Active, ColorRole::Foreground),
                                m_opacity);
    } else {
        return window()->color(window()->isActive() ? ColorGroup::Active : ColorGroup::Inactive, ColorRole::Foreground);
    }
}

//________________________________________________________________
bool Decoration::isDark() const
{
    return qGray(window()->color(ColorGroup::Active, ColorRole::TitleBar).rgb()) < 128;
}

//________________________________________________________________
qreal Decoration::unit() const
{
    // smallSpacing is 2 on Wayland; on X11 it follows the font DPI
    return settings()->smallSpacing() / 2.0;
}

//________________________________________________________________
DecorationMetrics::Corners Decoration::corners() const
{
    if (!settings()->isAlphaChannelSupported()) {
        return {};
    }
    return DecorationMetrics::cornersFor(m_scaledCornerRadius, isMaximized(), isMaximized() ? Qt::Edges() : window()->adjacentScreenEdges());
}

//________________________________________________________________
QPainterPath Decoration::titleBarShape() const
{
    const QRectF rect(QPointF(0, 0), QSizeF(size().width(), borderTop()));
    const auto c(corners());
    QPainterPath path;
    path.moveTo(rect.left(), rect.bottom());
    path.lineTo(rect.left(), rect.top() + c.topLeft);
    if (c.topLeft > 0) {
        path.arcTo(QRectF(rect.left(), rect.top(), 2 * c.topLeft, 2 * c.topLeft), 180, -90);
    }
    path.lineTo(rect.right() - c.topRight, rect.top());
    if (c.topRight > 0) {
        path.arcTo(QRectF(rect.right() - 2 * c.topRight, rect.top(), 2 * c.topRight, 2 * c.topRight), 90, -90);
    }
    path.lineTo(rect.right(), rect.bottom());
    path.closeSubpath();
    return path;
}

//________________________________________________________________
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
bool Decoration::init()
#else
void Decoration::init()
#endif
{
    // active state change animation
    // It is important start and end value are of the same type, hence 0.0 and not just 0
    m_animation->setStartValue(0.0);
    m_animation->setEndValue(1.0);
    // Linear to have the same easing as Raye animations
    m_animation->setEasingCurve(QEasingCurve::Linear);
    connect(m_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
        setOpacity(value.toReal());
    });

    m_shadowAnimation->setStartValue(0.0);
    m_shadowAnimation->setEndValue(1.0);
    m_shadowAnimation->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_shadowAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
        m_shadowOpacity = value.toReal();
        updateShadow();
    });

    // use DBus connection to update on raye configuration change
    auto dbus = QDBusConnection::sessionBus();
    dbus.connect(QString(),
                 QStringLiteral("/KGlobalSettings"),
                 QStringLiteral("org.kde.KGlobalSettings"),
                 QStringLiteral("notifyChange"),
                 this,
                 SLOT(reconfigure()));

    dbus.connect(QStringLiteral("org.kde.KWin"),
                 QStringLiteral("/org/kde/KWin"),
                 QStringLiteral("org.kde.KWin.TabletModeManager"),
                 QStringLiteral("tabletModeChanged"),
                 QStringLiteral("b"),
                 this,
                 SLOT(onTabletModeChanged(bool)));

    auto message = QDBusMessage::createMethodCall(QStringLiteral("org.kde.KWin"),
                                                  QStringLiteral("/org/kde/KWin"),
                                                  QStringLiteral("org.freedesktop.DBus.Properties"),
                                                  QStringLiteral("Get"));
    message.setArguments({QStringLiteral("org.kde.KWin.TabletModeManager"), QStringLiteral("tabletMode")});
    auto call = new QDBusPendingCallWatcher(dbus.asyncCall(message), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, call]() {
        QDBusPendingReply<QVariant> reply = *call;
        if (!reply.isError()) {
            onTabletModeChanged(reply.value().toBool());
        }

        call->deleteLater();
    });

    reconfigure();
    updateTitleBar();
    auto s = settings();
    connect(s.get(), &KDecoration3::DecorationSettings::borderSizeChanged, this, &Decoration::recalculateBorders);

    // a change in font might cause the borders to change
    connect(s.get(), &KDecoration3::DecorationSettings::fontChanged, this, &Decoration::recalculateBorders);
    connect(s.get(), &KDecoration3::DecorationSettings::spacingChanged, this, &Decoration::recalculateBorders);

    // buttons
    connect(s.get(), &KDecoration3::DecorationSettings::spacingChanged, this, &Decoration::updateButtonsGeometryDelayed);
    connect(s.get(), &KDecoration3::DecorationSettings::decorationButtonsLeftChanged, this, &Decoration::updateButtonsGeometryDelayed);
    connect(s.get(), &KDecoration3::DecorationSettings::decorationButtonsRightChanged, this, &Decoration::updateButtonsGeometryDelayed);

    // full reconfiguration (reload SettingsProvider before Decoration reads it)
    connect(s.get(), &KDecoration3::DecorationSettings::reconfigured, SettingsProvider::self(), &SettingsProvider::reconfigure, Qt::UniqueConnection);
    connect(s.get(), &KDecoration3::DecorationSettings::reconfigured, this, &Decoration::reconfigure);
    connect(SettingsProvider::self(), &SettingsProvider::lookChanged, this, [this]() {
        reconfigure();
        updateOpaque();
        // the borders may be the same (transparency turned off): ask again
        updateBlurRegion();
        // after the buttons took their new size
        updateButtonsGeometryDelayed();
        update();
    });
    connect(s.get(), &KDecoration3::DecorationSettings::reconfigured, this, &Decoration::updateButtonsGeometryDelayed);

    connect(window(), &KDecoration3::DecoratedWindow::activeChanged, this, &Decoration::recalculateBorders);
    connect(window(), &KDecoration3::DecoratedWindow::adjacentScreenEdgesChanged, this, &Decoration::recalculateBorders);
    connect(window(), &KDecoration3::DecoratedWindow::maximizedHorizontallyChanged, this, &Decoration::recalculateBorders);
    connect(window(), &KDecoration3::DecoratedWindow::maximizedVerticallyChanged, this, &Decoration::recalculateBorders);
    connect(window(), &KDecoration3::DecoratedWindow::shadedChanged, this, &Decoration::recalculateBorders);
    connect(window(), &KDecoration3::DecoratedWindow::captionChanged, this, [this]() {
        // update the caption area
        update(titleBar());
    });

    connect(window(), &KDecoration3::DecoratedWindow::activeChanged, this, &Decoration::updateAnimationState);
    connect(window(), &KDecoration3::DecoratedWindow::paletteChanged, this, &Decoration::recalculateBorders);
    connect(window(), &KDecoration3::DecoratedWindow::paletteChanged, this, &Decoration::updateShadow);
    // the window's icon under the same name in another colour: Raye's icons follow the accent
    connect(KIconLoader::global(), &KIconLoader::iconChanged, this, [this] {
        update();
    });
    connect(window(), &KDecoration3::DecoratedWindow::iconChanged, this, [this]() {
        update(titleBar());
    });
    connect(this, &KDecoration3::Decoration::bordersChanged, this, &Decoration::updateTitleBar);
    connect(this, &KDecoration3::Decoration::bordersChanged, this, &Decoration::updateButtonsGeometryDelayed);
    connect(window(), &KDecoration3::DecoratedWindow::adjacentScreenEdgesChanged, this, &Decoration::updateTitleBar);
    connect(window(), &KDecoration3::DecoratedWindow::widthChanged, this, &Decoration::updateTitleBar);
    connect(window(), &KDecoration3::DecoratedWindow::maximizedChanged, this, &Decoration::updateTitleBar);
    connect(window(), &KDecoration3::DecoratedWindow::maximizedChanged, this, &Decoration::updateOpaque);
    connect(window(), &KDecoration3::DecoratedWindow::activeChanged, this, [this]() {
        if (framed()) {
            update();
        }
    });
    connect(window(), &KDecoration3::DecoratedWindow::widthChanged, this, &Decoration::updateBlurRegion);
    connect(window(), &KDecoration3::DecoratedWindow::heightChanged, this, &Decoration::updateBlurRegion);
    connect(this, &KDecoration3::Decoration::bordersChanged, this, &Decoration::updateBlurRegion);

    connect(window(), &KDecoration3::DecoratedWindow::widthChanged, this, &Decoration::updateButtonsGeometry);
    connect(window(), &KDecoration3::DecoratedWindow::maximizedChanged, this, &Decoration::updateButtonsGeometry);
    connect(window(), &KDecoration3::DecoratedWindow::adjacentScreenEdgesChanged, this, &Decoration::updateButtonsGeometry);
    connect(window(), &KDecoration3::DecoratedWindow::shadedChanged, this, &Decoration::updateButtonsGeometry);

    connect(window(), &KDecoration3::DecoratedWindow::nextScaleChanged, this, &Decoration::updateScale);

    createButtons();
    updateShadow();
    updateOpaque();
    updateBlurRegion();
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return true;
#endif
}

//________________________________________________________________
void Decoration::updateTitleBar()
{
    // the whole title bar is the drag area: there is no border around it
    setTitleBar(QRectF(0, 0, window()->width(), borderTop()));
}

//________________________________________________________________
void Decoration::updateAnimationState()
{
    if (m_shadowAnimation->duration() > 0) {
        m_shadowAnimation->setDirection(window()->isActive() ? QAbstractAnimation::Forward : QAbstractAnimation::Backward);
        m_shadowAnimation->setEasingCurve(window()->isActive() ? QEasingCurve::OutCubic : QEasingCurve::InCubic);
        if (m_shadowAnimation->state() != QAbstractAnimation::Running) {
            m_shadowAnimation->start();
        }

    } else {
        updateShadow();
    }

    if (m_animation->duration() > 0) {
        m_animation->setDirection(window()->isActive() ? QAbstractAnimation::Forward : QAbstractAnimation::Backward);
        if (m_animation->state() != QAbstractAnimation::Running) {
            m_animation->start();
        }

    } else {
        update();
    }
}

//________________________________________________________________
qreal Decoration::borderSize(bool bottom, qreal scale) const
{
    const qreal pixelSize = KDecoration3::pixelSize(scale);
    const qreal baseSize = std::max<qreal>(pixelSize, KDecoration3::snapToPixelGrid(settings()->smallSpacing(), scale));
    if (m_internalSettings && (m_internalSettings->mask() & BorderSize)) {
        switch (m_internalSettings->borderSize()) {
        case InternalSettings::BorderNone:
            return 0;
        case InternalSettings::BorderNoSides:
            if (bottom) {
                return KDecoration3::snapToPixelGrid(std::max(4.0, baseSize + Metrics::Frame_FrameRadius), scale);
            } else {
                return 0;
            }
        default:
        case InternalSettings::BorderTiny:
            if (bottom) {
                return KDecoration3::snapToPixelGrid(std::max(4.0, baseSize), scale);
            } else {
                return baseSize;
            }
        case InternalSettings::BorderNormal:
            return baseSize * 2;
        case InternalSettings::BorderLarge:
            return baseSize * 3;
        case InternalSettings::BorderVeryLarge:
            return baseSize * 4;
        case InternalSettings::BorderHuge:
            return baseSize * 5;
        case InternalSettings::BorderVeryHuge:
            return baseSize * 6;
        case InternalSettings::BorderOversized:
            return baseSize * 10;
        }
    }
    // no exception: Raye windows have no border, whatever KWin's border size
    // setting says (see hasNoBorders())
    Q_UNUSED(baseSize)
    return 0;
}

//________________________________________________________________
void Decoration::reconfigure()
{
    m_internalSettings = SettingsProvider::self()->internalSettings(this);

    setScaledCornerRadius();

    // animation

    KSharedConfig::Ptr config = KSharedConfig::openConfig();
    const KConfigGroup cg(config, QStringLiteral("KDE"));

    m_animation->setDuration(0);
    // Syncing anis between client and decoration is troublesome, so we're not using
    // any animations right now.
    // m_animation->setDuration( cg.readEntry("AnimationDurationFactor", 1.0f) * 100.0f );

    // But the shadow is fine to animate like this!
    m_shadowAnimation->setDuration(cg.readEntry("AnimationDurationFactor", 1.0f) * 167.0f);

    // borders
    recalculateBorders();

    // shadow
    updateShadow();
}

QMarginsF Decoration::bordersFor(qreal scale) const
{
    if (glassLook()) {
        // the glass frame: 8 px at the sides and the bottom, a 30 px title bar.
        // A window with a title bar of its own starts right under the two edge
        // lines, so its buttons hang where those of every other window do.
        const qreal frame = KDecoration3::snapToPixelGrid(Glass::FrameWidth * unit(), scale);
        qreal top = isTopEdge() ? 0 : 2 * Glass::hairline(scale);
        if (!hideTitleBar()) {
            const qreal height = titleBarHeight(Glass::TitleBarHeight);
            top = KDecoration3::snapToPixelGrid(m_tabletMode ? height * 1.5 : height, scale);
        }
        return QMarginsF(isLeftEdge() ? 0 : frame, top, isRightEdge() ? 0 : frame, (window()->isShaded() || isBottomEdge()) ? 0 : frame);
    }

    if (retroLook() || flatLook()) {
        const Flat::Frame &flat = SettingsProvider::self()->flat();
        const qreal frame = KDecoration3::snapToPixelGrid((flat.isValid() ? flat.width : Retro::FrameWidth) * unit(), scale);
        qreal top = isTopEdge() ? 0 : frame;
        if (!hideTitleBar()) {
            const qreal height = titleBarHeight(flat.isValid() ? flat.titleHeight : Retro::TitleBarHeight);
            top = KDecoration3::snapToPixelGrid(m_tabletMode ? height * 1.5 : height, scale);
        }
        return QMarginsF(isLeftEdge() ? 0 : frame, top, isRightEdge() ? 0 : frame, (window()->isShaded() || isBottomEdge()) ? 0 : frame);
    }

    const qreal left = isLeftEdge() ? 0 : borderSize(false, scale);
    const qreal right = isRightEdge() ? 0 : borderSize(false, scale);
    const qreal bottom = (window()->isShaded() || isBottomEdge()) ? 0 : borderSize(true, scale);

    qreal top = 0;
    if (hideTitleBar()) {
        top = bottom;
    } else {
        // Windows' 32 px title bar
        const qreal height = titleBarHeight(DecorationMetrics::TitleBarHeight);
        top = KDecoration3::snapToPixelGrid(m_tabletMode ? height * 1.5 : height, scale);
    }
    return QMarginsF(left, top, right, bottom);
}

void Decoration::recalculateBorders()
{
    setBorders(bordersFor(window()->nextScale()));

    // an invisible 8 px resize band outside the window (Windows)
    const qreal extSize = KDecoration3::snapToPixelGrid(8 * unit(), window()->nextScale());
    qreal extSides = 0;
    qreal extTop = 0;
    qreal extBottom = 0;
    if (glassLook()) {
        // the frame itself is the resize area, where it is wide enough
        if (hideTitleBar() && !isTopEdge()) {
            extTop = extSize;
        }
    } else if (retroLook() || flatLook()) {
        // the thin frame and a band of the same width outside it
        const qreal band = KDecoration3::snapToPixelGrid(Retro::FrameWidth * unit(), window()->nextScale());
        extSides = isMaximizedHorizontally() ? 0 : band;
        extTop = extBottom = isMaximizedVertically() ? 0 : band;
    } else if (hasNoBorders()) {
        if (!isMaximizedHorizontally()) {
            extSides = extSize;
        }
        if (!isMaximizedVertically()) {
            extBottom = extSize;
            if (hideTitleBar()) {
                extTop = extSize;
            }
        }

    } else if (hasNoSideBorders() && !isMaximizedHorizontally()) {
        extSides = extSize;
    }

    setResizeOnlyBorders(QMarginsF(extSides, extTop, extSides, extBottom));

    // bottom corners round like the top ones; KWin clips the window to them.
    // When the decoration title bar is hidden (e.g. Files drawing its own tab
    // bar), the client surface extends to the top edge, so KWin must round the
    // top corners too or the square client covers the rounded outline arc.
    const auto c(corners());
    const bool roundTop(hideTitleBar() && hasNoBorders() && m_internalSettings->roundedCorners() && !framed());
    const bool roundBottom(hasNoBorders() && m_internalSettings->roundedCorners() && !framed());
    setBorderRadius(KDecoration3::BorderRadius(roundTop ? c.topLeft : 0,
                                               roundTop ? c.topRight : 0,
                                               roundBottom ? c.bottomRight : 0,
                                               roundBottom ? c.bottomLeft : 0));

    const QColor chosen(DecorationMetrics::chosenColor(m_internalSettings->outlineColor()));
    const int outlineWidth(m_internalSettings->outlineWidth());
    if (isMaximized() || !outlinesEnabled() || outlineWidth == 0 || (framed() && !chosen.isValid() && outlineWidth == 1)) {
        // these frames draw their own edges, until another line is chosen
        setBorderOutline(KDecoration3::BorderOutline());
    } else {
        // 1 px stroke.surface outline, or the accent with the accent border on
        // the Windows 10 look draws the accent around the window in use
        const bool accentBorder((m_internalSettings->accentBorder() || SettingsProvider::self()->windows10()) && window()->isActive());
        const auto color = chosen.isValid() && window()->isActive() ? chosen : DecorationMetrics::outlineColor(window()->color(ColorGroup::Active, ColorRole::TitleBar), isDark(),
                                                           window()->color(ColorGroup::Active, ColorRole::Foreground),
                                                           window()->palette().color(QPalette::Active, QPalette::Highlight),
                                                           accentBorder);
        const qreal thickness = std::max(KDecoration3::pixelSize(window()->nextScale()), KDecoration3::snapToPixelGrid(outlineWidth, window()->nextScale()));
        const bool roundOutline(roundBottom || glassLook());
        const auto radius = KDecoration3::BorderRadius(c.topLeft, c.topRight, roundOutline ? c.bottomRight : 0, roundOutline ? c.bottomLeft : 0);
        setBorderOutline(KDecoration3::BorderOutline(thickness, color, radius));
    }
}

//________________________________________________________________
void Decoration::createButtons()
{
    m_leftButtons = new KDecoration3::DecorationButtonGroup(KDecoration3::DecorationButtonGroup::Position::Left, this, &Button::create);
    m_rightButtons = new KDecoration3::DecorationButtonGroup(KDecoration3::DecorationButtonGroup::Position::Right, this, &Button::create);
    updateButtonsGeometry();
}

//________________________________________________________________
void Decoration::updateButtonsGeometryDelayed()
{
    QTimer::singleShot(0, this, &Decoration::updateButtonsGeometry);
}

//________________________________________________________________
void Decoration::updateButtonsGeometry()
{
    // caption buttons are 46x32 and touch each other, the top edge and the
    // right edge of the window, like Windows'
    const auto buttonList = m_leftButtons->buttons() + m_rightButtons->buttons();
    const bool chosenHeight = m_internalSettings && m_internalSettings->titleBarHeight() > 0 && !hideTitleBar();
    const auto sizes = buttonSizes();
    for (KDecoration3::DecorationButton *button : buttonList) {
        auto btn = static_cast<Button *>(button);
        // as tall as the title bar, which grows only for very large fonts
        qreal height = chosenHeight ? borderTop() : std::max<qreal>(borderTop(), btn->preferredSize().height());
        if (sizes.height > 0 && btn->isCaptionButton()) {
            height = std::min(height, KDecoration3::snapToPixelGrid(sizes.height * unit(), window()->scale()));
        }
        btn->setGeometry(QRectF(QPointF(0, 0), QSizeF(btn->preferredSize().width(), height)));
        if (glassButtons() && btn->isCaptionButton()) {
            // the caption buttons of the glass look have their own height
            const QSizeF own = btn->preferredSize();
            btn->setGeometry(QRectF(QPointF(0, 0), QSizeF(own.width(), hideTitleBar() ? own.height() : std::min<qreal>(own.height(), borderTop()))));
        }
        btn->setPadding(QMargins());
    }

    // round buttons and dots stand clear of the side, but not of the edge of the screen
    const qreal loose = looseButtons() ? KDecoration3::snapToPixelGrid(DecorationMetrics::LooseButtonsMargin * unit(), window()->scale()) : 0;
    const qreal glassMargin = glassButtons() ? KDecoration3::snapToPixelGrid(Glass::ButtonsRightMargin * unit(), window()->scale()) : 0;
    // under the two lines of the frame, or at the screen edge where there are none
    const qreal top = (glassButtons() && glassLook() && !isTopEdge()) ? 2 * Glass::hairline(window()->scale()) : 0;

    if (retroButtons()) {
        // separate buttons in the middle of the title bar's height
        const qreal scale = window()->scale();
        const qreal side = KDecoration3::snapToPixelGrid(Retro::ButtonsMargin * unit(), scale);
        for (auto *group : {m_leftButtons, m_rightButtons}) {
            if (group->buttons().isEmpty()) {
                continue;
            }
            const bool icon = group->buttons().constFirst()->type() == KDecoration3::DecorationButtonType::Menu;
            group->setSpacing(KDecoration3::snapToPixelGrid(Retro::ButtonsSpacing * unit(), scale));
            const qreal y = icon ? 0 : KDecoration3::snapToPixelGrid(std::max(0.0, borderTop() - group->geometry().height()) / 2, scale);
            group->setPos(QPointF(group == m_rightButtons ? size().width() - group->geometry().width() - side : icon ? 0 : side, y));
        }
        update();
        return;
    }

    if (!m_leftButtons->buttons().isEmpty()) {
        const bool menuFirst = m_leftButtons->buttons().constFirst()->type() == KDecoration3::DecorationButtonType::Menu;
        m_leftButtons->setSpacing(0);
        m_leftButtons->setPos(menuFirst ? QPointF(0, 0) : QPointF(isLeftEdge() ? 0 : std::max(loose, glassMargin), top));
    }

    if (!m_rightButtons->buttons().isEmpty()) {
        m_rightButtons->setSpacing(0);
        const qreal margin = isRightEdge() ? 0 : std::max(loose, glassMargin);
        m_rightButtons->setPos(QPointF(size().width() - m_rightButtons->geometry().width() - margin, top));
    }

    update();
}

//________________________________________________________________
void Decoration::paint(QPainter *painter, const QRectF &repaintRegion)
{
    auto s = settings();
    if (glassLook()) {
        const QRectF frame(QPointF(0, 0), size());
        const QRectF client = window()->isShaded() ? QRectF() : frame.adjusted(borderLeft(), borderTop(), -borderRight(), -borderBottom());
        const QColor accent = window()->palette().color(QPalette::Active, QPalette::Highlight);
        Qt::Edges edges;
        edges.setFlag(Qt::LeftEdge, !isLeftEdge());
        edges.setFlag(Qt::TopEdge, !isTopEdge());
        edges.setFlag(Qt::RightEdge, !isRightEdge());
        edges.setFlag(Qt::BottomEdge, !isBottomEdge());
        Glass::paintFrame(painter, frame, client, glassRadius(), Glass::specFor(isDark(), window()->isActive(), glassPlain(), accent), window()->scale(), edges);
        if (!hideTitleBar()) {
            paintTitleBar(painter, repaintRegion);
        }
        return;
    }
    if (retroLook()) {
        const QRectF frame(QPointF(0, 0), size());
        const QRectF client = window()->isShaded() ? QRectF() : frame.adjusted(borderLeft(), borderTop(), -borderRight(), -borderBottom());
        const auto c(corners());
        Retro::paintFrame(painter, frame, client, hideTitleBar() ? 0 : borderTop(), c.topLeft, c.topRight,
                          Retro::specFor(isDark(), window()->isActive()), isMaximized() ? 0 : Glass::hairline(window()->scale()));
        if (!hideTitleBar()) {
            paintTitleBar(painter, repaintRegion);
        }
        return;
    }
    if (flatLook()) {
        const QRectF frame(QPointF(0, 0), size());
        const QRectF client = window()->isShaded() ? QRectF() : frame.adjusted(borderLeft(), borderTop(), -borderRight(), -borderBottom());
        Flat::paint(painter, frame, client, titleBarColor());
        if (!hideTitleBar()) {
            paintTitleBar(painter, repaintRegion);
        }
        return;
    }
    // a window with borders (window rule) gets them filled with the title bar colour
    if (!window()->isShaded() && hasBorders()) {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);
        painter->setBrush(titleBarColor());
        if (!hideTitleBar()) {
            painter->setClipRect(QRectF(0, borderTop(), size().width(), size().height() - borderTop()), Qt::IntersectClip);
        }
        painter->drawRect(rect());
        painter->restore();
    }

    if (!hideTitleBar()) {
        paintTitleBar(painter, repaintRegion);
    }

    if (hasBorders() && !s->isAlphaChannelSupported()) {
        const QColor borderColor = borderOutline().color();
        if (borderColor.alphaF() > 0) {
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing, false);
            painter->setBrush(Qt::NoBrush);
            painter->setPen(borderColor);
            painter->drawRect(rect().adjusted(0, 0, -1, -1));
            painter->restore();
        }
    }
}

//________________________________________________________________
void Decoration::paintTitleBar(QPainter *painter, const QRectF &repaintRegion)
{
    const QRectF rect(QPointF(0, 0), QSizeF(size().width(), borderTop()));
    if (!rect.intersects(repaintRegion)) {
        return;
    }

    // the title bar continues the window: same colour active or not (Mica)
    if (!framed()) {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);
        painter->setBrush(titleBarColor());
        painter->drawPath(titleBarShape());
        painter->restore();
    }

    // the window icon, 16 px at 12 px from the left, when no button sits there
    if (m_leftButtons->buttons().isEmpty() && !window()->icon().isNull()) {
        const qreal iconSize(DecorationMetrics::IconSize * unit());
        const QRectF iconRect(KDecoration3::snapToPixelGrid(DecorationMetrics::IconMargin * unit(), window()->scale()),
                              KDecoration3::snapToPixelGrid((borderTop() - iconSize) / 2, window()->scale()),
                              iconSize,
                              iconSize);
        window()->icon().paint(painter, iconRect.toRect(), Qt::AlignCenter);
    }

    // caption: 12 px Medium, left-aligned, elided at the end
    painter->setFont(settings()->font());
    painter->setPen(fontColor());
    const auto [captionRectangle, alignment] = captionRect();
    const QString caption = painter->fontMetrics().elidedText(window()->caption(), Qt::ElideRight, captionRectangle.width());
    if (glassLook()) {
        // on glass the title sits on a soft glow, so it reads over any wallpaper
        painter->setPen(Glass::captionGlow(isDark()));
        const qreal reach = unit();
        for (const QPointF &offset : {QPointF(-reach, 0), QPointF(reach, 0), QPointF(0, -reach), QPointF(0, reach), QPointF(-reach, -reach),
                                      QPointF(reach, -reach), QPointF(-reach, reach), QPointF(reach, reach)}) {
            painter->drawText(captionRectangle.translated(offset), alignment | Qt::TextSingleLine, caption);
        }
        painter->setPen(Glass::captionColor(isDark()));
    } else if (retroLook()) {
        const Retro::Spec spec(Retro::specFor(isDark(), window()->isActive()));
        painter->setPen(spec.captionShadow);
        painter->drawText(captionRectangle.translated(unit(), unit()), alignment | Qt::TextSingleLine, caption);
        painter->setPen(spec.caption);
    }
    painter->drawText(captionRectangle, alignment | Qt::TextSingleLine, caption);

    // draw all buttons
    paintButtons(m_leftButtons, painter, repaintRegion);
    paintButtons(m_rightButtons, painter, repaintRegion);
}

//________________________________________________________________
void Decoration::paintButtons(KDecoration3::DecorationButtonGroup *group, QPainter *painter, const QRectF &repaintRegion)
{
    const auto buttons = group->buttons();
    if (glassButtons() && !buttons.isEmpty() && buttons.constFirst()->type() != KDecoration3::DecorationButtonType::Menu) {
        // one row, round at the bottom, a line between the buttons
        const QRectF row(group->geometry());
        const qreal radius = Glass::ButtonsRadius * unit();
        const Glass::Spec spec = Glass::specFor(isDark(), window()->isActive(), buttonsPlain(), QColor());
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setClipPath(Glass::buttonsShape(row, radius), Qt::IntersectClip);
        group->paint(painter, repaintRegion);
        painter->restore();
        QList<qreal> separators;
        for (int i = 1; i < buttons.size(); ++i) {
            if (buttons.at(i)->isVisible()) {
                separators.append(buttons.at(i)->geometry().left());
            }
        }
        Glass::paintButtonLines(painter, row, separators, radius, spec, window()->scale());
        return;
    }
    group->paint(painter, repaintRegion);
}

//________________________________________________________________
bool Decoration::glassButtons() const
{
    return buttonStyle() == InternalSettings::ButtonsGlass || (glassLook() && buttonStyle() == InternalSettings::ButtonsAuto);
}

//________________________________________________________________
bool Decoration::buttonsPlain() const
{
    return glassPlain() || !glassLook();
}

//________________________________________________________________
QColor Decoration::closeColor() const
{
    return m_internalSettings ? DecorationMetrics::chosenColor(m_internalSettings->closeColor()) : QColor();
}

//________________________________________________________________
DecorationMetrics::ButtonSizes Decoration::buttonSizes() const
{
    using DecorationMetrics::Family;
    const Family family = glassButtons()                               ? Family::Glass
        : retroButtons()                                  ? Family::Retro
        : buttonStyle() == InternalSettings::ButtonsRound ? Family::Round
        : buttonStyle() == InternalSettings::ButtonsDots  ? Family::Dots
                                                          : Family::Wide;
    if (!m_internalSettings) {
        return DecorationMetrics::buttonSizes(family, 0, 0, 0, family == Family::Glass);
    }
    const int wide = m_internalSettings->wideClose();
    const bool wideClose = wide == InternalSettings::WideCloseYes || (wide == InternalSettings::WideCloseAuto && family == Family::Glass);
    return DecorationMetrics::buttonSizes(family, m_internalSettings->buttonWidth(), m_internalSettings->buttonHeight(), m_internalSettings->signSize(), wideClose);
}

//________________________________________________________________
qreal Decoration::titleBarHeight(int own) const
{
    const qreal font = QFontMetrics(settings()->font()).height();
    const int chosen = m_internalSettings ? m_internalSettings->titleBarHeight() : 0;
    // a very large title font still fits
    return chosen > 0 ? std::max<qreal>(chosen * unit(), font + 4 * unit()) : std::max<qreal>(own * unit(), font + 8 * unit());
}

//________________________________________________________________
bool Decoration::looseButtons() const
{
    return buttonStyle() == InternalSettings::ButtonsRound || buttonStyle() == InternalSettings::ButtonsDots;
}

//________________________________________________________________
int Decoration::buttonStyle() const
{
    return m_internalSettings ? m_internalSettings->buttonStyle() : int(InternalSettings::ButtonsAuto);
}

//________________________________________________________________
int Decoration::buttonSize() const
{
    const int baseSize = m_tabletMode ? settings()->gridUnit() * 2 : settings()->gridUnit();
    switch (m_internalSettings->buttonSize()) {
    case InternalSettings::ButtonTiny:
        return baseSize;
    case InternalSettings::ButtonSmall:
        return baseSize * 1.5;
    default:
    case InternalSettings::ButtonDefault:
        return baseSize * 2;
    case InternalSettings::ButtonLarge:
        return baseSize * 2.5;
    case InternalSettings::ButtonVeryLarge:
        return baseSize * 3.5;
    }
}

void Decoration::onTabletModeChanged(bool mode)
{
    m_tabletMode = mode;
    Q_EMIT tabletModeChanged();

    recalculateBorders();
    updateButtonsGeometry();
}

//________________________________________________________________
qreal Decoration::captionHeight() const
{
    return borderTop();
}

//________________________________________________________________
QPair<QRectF, Qt::Alignment> Decoration::captionRect() const
{
    if (hideTitleBar()) {
        return qMakePair(QRectF(), Qt::AlignCenter);
    }

    // after the icon (or the left buttons) by 12 px, up to the caption buttons
    const qreal margin(DecorationMetrics::IconMargin * unit());
    qreal leftOffset = margin;
    if (!m_leftButtons->buttons().isEmpty()) {
        leftOffset = m_leftButtons->geometry().x() + m_leftButtons->geometry().width() + margin;
    } else if (!window()->icon().isNull()) {
        leftOffset = margin + DecorationMetrics::IconSize * unit() + margin;
    }
    const qreal rightOffset = m_rightButtons->buttons().isEmpty() ? margin : size().width() - m_rightButtons->geometry().x() + margin / 2;
    leftOffset = KDecoration3::snapToPixelGrid(leftOffset, window()->scale());

    const QRectF maxRect(leftOffset, 0, std::max<qreal>(0, size().width() - leftOffset - rightOffset), captionHeight());

    if (flatLook() && SettingsProvider::self()->flat().centered) {
        // in the middle of the window, or of what is left when it does not fit there
        const qreal side(std::max(leftOffset, rightOffset));
        const QRectF middle(side, 0, std::max<qreal>(0, size().width() - 2 * side), captionHeight());
        const bool fits(QFontMetricsF(settings()->font()).horizontalAdvance(window()->caption()) <= middle.width());
        return qMakePair(fits ? middle : maxRect, Qt::AlignCenter);
    }

    switch (m_internalSettings->titleAlignment()) {
    case InternalSettings::AlignRight:
        return qMakePair(maxRect, Qt::AlignVCenter | Qt::AlignRight);
    case InternalSettings::AlignCenter:
    case InternalSettings::AlignCenterFullWidth:
        return qMakePair(maxRect, Qt::AlignCenter);
    case InternalSettings::AlignLeft:
    default:
        return qMakePair(maxRect, Qt::AlignVCenter | Qt::AlignLeft);
    }
}

//________________________________________________________________
void Decoration::updateShadow()
{
    // Animated case, no cached shadow object
    if ((m_shadowAnimation->state() == QAbstractAnimation::Running) && (m_shadowOpacity != 0.0) && (m_shadowOpacity != 1.0)) {
        setShadow(createShadowObject(m_shadowOpacity));
        return;
    }

    if (g_shadowSizeEnum != m_internalSettings->shadowSize() || g_shadowStrength != m_internalSettings->shadowStrength()
        || g_shadowColor != m_internalSettings->shadowColor() || g_shadowDark != isDark() || g_shadowRadius != m_scaledCornerRadius) {
        g_sShadow.reset();
        g_sShadowInactive.reset();
        g_shadowSizeEnum = m_internalSettings->shadowSize();
        g_shadowStrength = m_internalSettings->shadowStrength();
        g_shadowColor = m_internalSettings->shadowColor();
        g_shadowDark = isDark();
        g_shadowRadius = m_scaledCornerRadius;
    }

    // larger on the active window, smaller on the others (Windows)
    if (!g_sShadow) {
        g_sShadow = createShadowObject(1.0);
        g_sShadowInactive = createShadowObject(0.0);
    }
    setShadow(window()->isActive() ? g_sShadow : g_sShadowInactive);
}

//________________________________________________________________
std::shared_ptr<KDecoration3::DecorationShadow> Decoration::createShadowObject(qreal activeness)
{
    const qreal sizeFactor(shadowSizeFactor(m_internalSettings->shadowSize()));
    if (sizeFactor <= 0) {
        // If shadows are disabled, return nothing
        return nullptr;
    }

    const auto spec = DecorationMetrics::shadowFor(isDark(), activeness, m_internalSettings->shadowStrength() / 255.0);
    const int radius = qMax(1, qRound(spec.radius * sizeFactor * unit()));
    const QPoint offset(0, qRound(spec.offsetY * sizeFactor * unit()));

    // the shadow colour: black on night, the dark ink on day, unless the
    // user picked another colour
    QColor color(m_internalSettings->shadowColor());
    if (color == QColor(Qt::black) && !isDark()) {
        color = QColor(0x1A, 0x10, 0x28);
    }
    auto withOpacity = [](QColor c, qreal opacity) -> QColor {
        c.setAlphaF(qBound(0.0, opacity, 1.0));
        return c;
    };

    const QSize boxSize = BoxShadowRenderer::calculateMinimumBoxSize(radius);

    BoxShadowRenderer shadowRenderer;
    shadowRenderer.setBorderRadius(m_scaledCornerRadius + 0.5);
    shadowRenderer.setBoxSize(boxSize);
    shadowRenderer.addShadow(offset, radius, withOpacity(color, spec.opacity));
    // a tight contact shadow keeps the edge readable on any wallpaper
    shadowRenderer.addShadow(QPoint(0, qRound(unit())), qMax(1, qRound(4 * unit())), withOpacity(color, spec.opacity * 0.4));

    QImage shadowTexture = shadowRenderer.render();

    QPainter painter(&shadowTexture);
    painter.setRenderHint(QPainter::Antialiasing);

    const QRectF outerRect = shadowTexture.rect();

    QRectF boxRect(QPoint(0, 0), boxSize);
    boxRect.moveCenter(outerRect.center());

    // Mask out inner rect.
    const QMarginsF padding = QMarginsF(boxRect.left() - outerRect.left() - Metrics::Shadow_Overlap - offset.x(),
                                        boxRect.top() - outerRect.top() - Metrics::Shadow_Overlap - offset.y(),
                                        outerRect.right() - boxRect.right() - Metrics::Shadow_Overlap + offset.x(),
                                        outerRect.bottom() - boxRect.bottom() - Metrics::Shadow_Overlap + offset.y());
    QRectF innerRect = outerRect - padding;
    // Push the shadow slightly under the window, which helps avoiding glitches with fractional scaling
    innerRect.adjust(2, 2, -2, -2);

    painter.setPen(Qt::NoPen);
    painter.setBrush(Qt::black);
    painter.setCompositionMode(QPainter::CompositionMode_DestinationOut);
    painter.drawRoundedRect(innerRect, m_scaledCornerRadius + 0.5, m_scaledCornerRadius + 0.5);

    painter.end();

    auto ret = std::make_shared<KDecoration3::DecorationShadow>();
    ret->setPadding(padding);
    ret->setInnerShadowRect(QRectF(outerRect.center(), QSizeF(1, 1)));
    ret->setShadow(shadowTexture);
    return ret;
}

void Decoration::setScaledCornerRadius()
{
    // On X11, the smallSpacing value is used for scaling.
    // On Wayland, this value has constant factor of 2.
    // Removing it will break radius scaling on X11.
    const SettingsProvider *provider(SettingsProvider::self());
    const qreal share(DecorationMetrics::cornerRadiusFor(provider->look(), provider->corners()) / DecorationMetrics::CornerRadius);
    m_scaledCornerRadius = share <= 0
        ? 0
        : KDecoration3::snapToPixelGrid(Metrics::Frame_FrameRadius * settings()->smallSpacing() * share, window()->nextScale());
}

void Decoration::updateScale()
{
    setScaledCornerRadius();
    recalculateBorders();
}
} // namespace

#include "rayedecoration.moc"
