// SPDX-License-Identifier: GPL-3.0-or-later

#include "popuplayer.h"

#include <LayerShellQt/Window>

#include <QGuiApplication>
#include <QPainter>
#include <QPlatformSurfaceEvent>
#include <QScreen>

namespace
{
constexpr const char *PlasmaDialog = "PlasmaQuick::Dialog";

void place(QWindow *window, LayerShellQt::Window *layer)
{
    QScreen *screen = QGuiApplication::screenAt(window->position());
    if (!screen)
        screen = window->screen();
    if (!screen)
        return;
    layer->setScreen(screen);
    layer->setMargins(PopupLayer::margins(window->position(), screen->geometry()));
}
}

ClickCatcher::ClickCatcher(QScreen *screen)
{
    using Layer = LayerShellQt::Window;
    setFlags(Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus);
    QSurfaceFormat clear = format();
    clear.setAlphaBufferSize(8);
    setFormat(clear);
    setScreen(screen);
    setGeometry(screen->geometry());
    if (Layer *layer = Layer::get(this)) {
        layer->setScope(QString::fromLatin1(PopupLayer::OutsideScope));
        layer->setScreen(screen);
        layer->setLayer(Layer::LayerTop);
        layer->setAnchors(Layer::Anchors(Layer::AnchorTop) | Layer::AnchorBottom | Layer::AnchorLeft | Layer::AnchorRight);
        // off the taskbar: a right click on another button moves the menu
        layer->setExclusiveZone(0);
        layer->setKeyboardInteractivity(Layer::KeyboardInteractivityNone);
    }
}

void ClickCatcher::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.fillRect(QRect(QPoint(0, 0), size()), Qt::transparent);
}

void ClickCatcher::mousePressEvent(QMouseEvent *)
{
    Q_EMIT clicked();
}

PopupLayer::PopupLayer(QObject *app)
    : QObject(app)
{
    app->installEventFilter(this);
}

QMargins PopupLayer::margins(const QPoint &position, const QRect &screen)
{
    return {position.x() - screen.x(), position.y() - screen.y(), 0, 0};
}

bool PopupLayer::eventFilter(QObject *watched, QEvent *event)
{
    // the platform window is there and not shown yet: the last moment to say
    // what kind of surface it gets
    if (event->type() == QEvent::PlatformSurface
        && static_cast<QPlatformSurfaceEvent *>(event)->surfaceEventType() == QPlatformSurfaceEvent::SurfaceCreated
        && watched->inherits(PlasmaDialog))
        adopt(static_cast<QWindow *>(watched));
    return false;
}

void PopupLayer::adopt(QWindow *window)
{
    using Layer = LayerShellQt::Window;
    Layer *layer = Layer::get(window);
    if (!layer)
        return;
    const bool menu = !window->flags().testFlag(Qt::WindowDoesNotAcceptFocus);
    layer->setScope(QString::fromLatin1(Scope));
    // a menu is over the surface that waits for the click outside
    layer->setLayer(menu ? Layer::LayerOverlay : Layer::LayerTop);
    layer->setAnchors(Layer::Anchors(Layer::AnchorTop) | Layer::AnchorLeft);
    // the taskbar's reserved edge does not move it
    layer->setExclusiveZone(-1);
    // a menu gets the keys
    layer->setKeyboardInteractivity(menu ? Layer::KeyboardInteractivityOnDemand : Layer::KeyboardInteractivityNone);
    place(window, layer);
    const auto moved = [window, layer] { place(window, layer); };
    connect(window, &QWindow::xChanged, layer, moved);
    connect(window, &QWindow::yChanged, layer, moved);
    // a move of a hidden window is only told once it shows
    connect(window, &QWindow::visibleChanged, layer, moved);
    if (!menu)
        return;
    connect(window, &QWindow::visibleChanged, this, [this, window](bool shown) {
        if (shown)
            catchClicks(window);
    });
    // the first time it is told before the platform window is there
    if (window->isVisible())
        QMetaObject::invokeMethod(window, [this, window] {
            if (window->isVisible())
                catchClicks(window);
        }, Qt::QueuedConnection);
}

void PopupLayer::catchClicks(QWindow *menu)
{
    const auto screens = QGuiApplication::screens();
    for (QScreen *screen : screens) {
        auto *catcher = new ClickCatcher(screen);
        connect(catcher, &ClickCatcher::clicked, menu, [menu] { menu->setVisible(false); });
        connect(menu, &QWindow::visibleChanged, catcher, [catcher](bool shown) {
            if (!shown)
                catcher->deleteLater();
        });
        connect(menu, &QObject::destroyed, catcher, &QObject::deleteLater);
        connect(screen, &QObject::destroyed, catcher, &QObject::deleteLater);
        catcher->show();
    }
}
