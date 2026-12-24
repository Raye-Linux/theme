// The taskbar's right-click menu and the preview of an app are Plasma
// dialogs: windows of their own, which KWin puts where they ask. Hyprland
// knows no such request and tiled them like an app's window, with a button
// on the taskbar. Here each one becomes a layer surface at its place.
//
// A click elsewhere closes a menu. Hyprland does not tell the menu when that
// click is on the window used last, so a clear surface waits for it behind
// the menu on every screen, off the taskbar, as behind Start (Flyout.qml).
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QMargins>
#include <QObject>
#include <QRasterWindow>
#include <QRect>
#include <QWindow>

class ClickCatcher : public QRasterWindow
{
    Q_OBJECT

public:
    explicit ClickCatcher(QScreen *screen);

Q_SIGNALS:
    void clicked();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
};

class PopupLayer : public QObject
{
    Q_OBJECT

public:
    // watches the windows of the application this is a child of
    explicit PopupLayer(QObject *app);

    // the layer rules of hyprland.conf know the surfaces by this name
    static constexpr const char *Scope = "raye-menu";
    static constexpr const char *OutsideScope = "raye-menu-outside";

    // from the top left corner of its screen to the window
    static QMargins margins(const QPoint &position, const QRect &screen);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void adopt(QWindow *window);
    // on every screen while this menu is open
    void catchClicks(QWindow *menu);
};
