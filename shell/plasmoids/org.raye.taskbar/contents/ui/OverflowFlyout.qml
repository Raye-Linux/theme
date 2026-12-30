// The flyout of the "..." button: the apps that do not fit on the
// taskbar, five to a row, on the Raye acrylic above the button. A click
// does what it does on the taskbar, then the flyout closes.
import QtQuick
import org.kde.plasma.core as PlasmaCore
import org.raye.ui
import org.raye.shell

import "taskbarlogic.js" as Logic

Item {
    id: flyout

    property Item bar
    property Item anchorItem

    readonly property int columns: 5
    readonly property int hidden: bar ? bar.buttonCount - bar.visibleCount : 0
    readonly property bool opened: window.visible
    readonly property string edge: bar && bar.edge ? bar.edge : ShellTokens.barEdge

    onHiddenChanged: if (hidden <= 0) close()
    Component.onDestruction: window.visible = false

    function open() {
        if (hidden <= 0 || !anchorItem)
            return
        place()
        window.visible = true
        window.requestActivate()
        frame.forceActiveFocus()
        entrance.restart()
    }

    function close() {
        window.visible = false
    }

    // centred on the button, the flyout gap off the taskbar, on the side
    // of the screen away from its edge
    function place() {
        if (!anchorItem)
            return
        // asked of the button: the panel does not tell QML its screen
        const screen = Qt.rect(anchorItem.Screen.virtualX, anchorItem.Screen.virtualY, anchorItem.Screen.width, anchorItem.Screen.height)
        const p = anchorItem.mapToGlobal(0, 0)
        const at = BarEdge.place(edge, screen, ShellTokens.taskbarHeight, ShellTokens.flyoutGap, frame.width, frame.height,
                                 "anchor", { x: p.x, y: p.y, width: anchorItem.width, height: anchorItem.height }, ShellTokens.screenGap)
        window.x = at.x
        window.y = at.y
    }

    Connections {
        target: flyout.opened ? flyout.anchorItem : null
        function onXChanged() { flyout.place() }
        function onYChanged() { flyout.place() }
    }

    // a window of its own, as the taskbar's menus have: a popup of the
    // panel took the press on the button for a click outside, and was
    // closed again by the keyboard leaving the one before it
    PlasmaCore.Dialog {
        id: window

        location: PlasmaCore.Types.Floating
        type: PlasmaCore.Dialog.AppletPopup
        backgroundHints: PlasmaCore.Dialog.NoBackground
        hideOnWindowDeactivate: true
        visible: false

        mainItem: FocusScope {
            id: frame
            objectName: "overflowFrame"
            readonly property int padding: 8
            // counted, not read off the grid, which is still empty when the
            // window is placed
            function span(buttons) {
                return Math.max(0, buttons * (ShellTokens.buttonSize + grid.spacing) - grid.spacing)
            }
            width: span(grid.columns) + 2 * padding
            height: span(Math.ceil(flyout.hidden / grid.columns)) + 2 * padding
            onWidthChanged: if (window.visible) flyout.place()
            onHeightChanged: if (window.visible) flyout.place()

            Keys.onEscapePressed: flyout.close()

            AcrylicSurface {
                anchors.fill: parent
                focused: frame.activeFocus
            }

            ParallelAnimation {
                id: entrance
                NumberAnimation { target: frame; property: "opacity"; from: 0; to: 1; duration: ShellTokens.durationFast; easing: Motion.entrance }
                NumberAnimation { target: grid; property: "y"; from: frame.padding + ShellTokens.menuSlide; to: frame.padding; duration: ShellTokens.durationFast; easing: Motion.entrance }
            }

            Grid {
                id: grid
                objectName: "overflowGrid"
                x: frame.padding
                y: frame.padding
                columns: Math.max(1, Math.min(flyout.columns, flyout.hidden))
                spacing: 4

                Repeater {
                    model: flyout.bar ? flyout.bar.model : null

                    delegate: TaskButton {
                        required property int index
                        required property var model

                        // only the buttons the taskbar has no room for
                        visible: flyout.bar && index >= flyout.bar.visibleCount
                        width: visible ? ShellTokens.buttonSize : 0
                        height: visible ? ShellTokens.buttonSize : 0

                        title: model.display || model.AppName || ""
                        iconSource: model.decoration || ""
                        isLauncher: !!model.IsLauncher
                        isStartup: !!model.IsStartup
                        isActive: !!model.IsActive
                        isMinimized: !!model.IsMinimized
                        demandsAttention: !!model.IsDemandingAttention
                        childCount: model.ChildCount || 0
                        flashing: flyout.bar ? flyout.bar.settings.flashing : true
                        count: flyout.bar && flyout.bar.settings.badges
                               ? (flyout.bar.badgeCounts[Logic.appKey(model.LauncherUrlWithoutIcon, model.AppId)] || 0) : 0

                        onClicked: (mouseButton, shift, ctrl) => {
                            flyout.bar.click(index, mouseButton, shift, ctrl)
                            flyout.close()
                        }
                        onContextMenuRequested: {
                            flyout.close()
                            flyout.bar.openJumpList(index)
                        }

                        RayeTooltip {
                            visible: parent.hovered && parent.title !== ""
                            text: parent.title
                        }
                    }
                }
            }
        }
    }
}
