// The row of app buttons. It knows nothing of Plasma: the tasks come
// from `model` (Plasma's tasks model in the applet, a list in the tests)
// and every action goes to `controller`, which gives:
//   counts()            { grouped, ungrouped, closed } buttons, see Logic.fit()
//   revision            changes when counts() would answer differently
//   launch(i) newInstance(i) activate(i) minimize(i) cycle(i)
//   openUrls(i, urls) move(from, to) (gives the new place) isPinned(i) togglePin(i) close(i)
// Options come from `settings` (ShellSettings in the applet).
import QtQuick
import org.raye.ui
import org.raye.shell

import "taskbarlogic.js" as Logic

FocusScope {
    id: taskBar

    property var model
    property var controller
    property var settings: ShellSettings
    // unread counts by app key (Logic.appKey), for the badges
    property var badgeCounts: ({})
    // the Start applet sits right before the taskbar and centres the whole
    // group itself: the row then starts at the taskbar's left edge
    property bool groupedWithStart: false
    // the screen edge the taskbar is on; on a side the buttons are stacked
    // from the top, icons only (a label does not fit across the bar)
    property string edge: ShellTokens.barEdge
    readonly property bool vertical: edge === "left" || edge === "right"
    // the room along the bar, and across it
    readonly property real alongLength: vertical ? height : width
    readonly property real acrossLength: vertical ? width : height

    readonly property var counts: {
        void (controller ? controller.revision : 0)
        return controller ? controller.counts() : ({ grouped: 0, ungrouped: 0 })
    }
    readonly property var layout: Logic.fit(vertical ? "always" : settings.combine, settings.smallButtons,
                                            counts.grouped, counts.ungrouped, alongLength, windows10,
                                            windows7 && !vertical, counts.closed)
    readonly property bool labels: layout.labels
    // What the model is asked: a button for each window. A moment after the
    // labels: the model regroups at once, which changes the counts the layout
    // is made from, and may be in the middle of telling of a new window.
    property bool ungrouped: false
    onLabelsChanged: Qt.callLater(regroup)
    function regroup() {
        ungrouped = labels
    }
    readonly property bool small: layout.small
    readonly property bool overflowing: layout.overflow
    // square buttons as tall as the taskbar, side by side
    readonly property bool windows10: settings.windows10 === true
    // glass buttons, nearly as tall as the taskbar
    readonly property bool windows7: settings.windows7 === true
    readonly property bool retro: settings.retro === true
    readonly property int visibleCount: Math.min(layout.visible, buttonCount)
    readonly property int buttonCount: repeater.count
    // the room there is when nothing is left free before Start; 0: not known
    property real fullRoom: 0
    // the room the row wants, for the Start applet's centring
    readonly property int wantedWidth: Logic.wantedWidth(vertical ? "always" : settings.combine, settings.smallButtons,
                                                         counts.grouped, counts.ungrouped, alongLength, fullRoom, windows10,
                                                         counts.closed)
    readonly property int rowWidth: Logic.startOf(visibleCount, layout.steps, layout.pitch) + (overflowing ? Logic.overflowPitch : 0)
    readonly property int rowX: groupedWithStart || vertical ? 0 : Logic.rowStart(settings.alignment, rowWidth, width)
    property int currentIndex: -1
    // a button being dragged to a new place: from where, to where for now
    property int dragFrom: -1
    property int dragTo: -1
    // the dropped button, eased from where it was let go into its place
    property int landIndex: -1
    property real landOffset: 0
    // the frame the new order is put in: nothing slides then
    property bool settling: false
    readonly property bool menuOpen: jumpListLoader.item ? jumpListLoader.item.opened === true : false

    signal escaped()
    // a right-click on the taskbar outside the buttons, at x, y in this item
    signal emptyMenuRequested(real x, real y)

    // Puts the order seen when the button is let go in the model. The
    // others are already in their places; the dropped one eases from the
    // pointer into its own.
    function drop(from, dx) {
        // from where it was shown, held in the row, not from the pointer
        dx = Logic.clampedShift(from, dx, layout.pitch, visibleCount, layout.steps)
        const to = dragTo < 0 ? from : dragTo
        settling = true
        landing.stop()
        // the widths before the move: the model may change them at once
        const steps = layout.steps
        dragFrom = -1
        dragTo = -1
        const b = buttonAt(from)
        if (b)
            b.dragOffset = 0
        // among the windows of an app that keep together it can land before
        const place = to !== from && controller ? controller.move(from, to) ?? to : to
        landOffset = Logic.startOf(from, steps, layout.pitch) + dx
                   - Logic.startOf(place, Logic.shownSteps(steps, from, place), layout.pitch)
        landIndex = place
        landing.restart()
        Qt.callLater(() => settling = false)
    }

    NumberAnimation {
        id: landing
        target: taskBar
        property: "landOffset"
        to: 0
        duration: ShellTokens.durationFast
        easing: Motion.pointToPoint
        onStopped: taskBar.landIndex = -1
    }

    function buttonAt(index) {
        return repeater.itemAt(index)
    }

    function trigger(index, action) {
        if (!controller || index < 0 || index >= buttonCount)
            return
        switch (action) {
        case "launch": controller.launch(index); break
        case "newInstance": controller.newInstance(index); break
        case "activate": controller.activate(index); break
        case "minimize": controller.minimize(index); break
        case "cycle": controller.cycle(index); break
        }
    }

    function click(index, mouseButton, shift, ctrl) {
        const b = buttonAt(index)
        if (!b)
            return
        closeOverflow()
        trigger(index, Logic.clickAction({ isLauncher: b.isLauncher, isStartup: b.isStartup,
                                           isActive: b.isActive, isMinimized: b.isMinimized,
                                           childCount: b.childCount }, mouseButton, shift, ctrl))
    }

    // Meta+1...9 (plasmashell calls the applet, which calls this)
    function activateTaskAtIndex(index) {
        const i = Logic.indexForNumber(Number(index) + 1, buttonCount)
        if (i >= 0)
            click(i, "left", false, false)
    }

    readonly property bool overflowOpened: overflowLoader.item ? overflowLoader.item.opened === true : false
    function openOverflow() {
        if (!overflowButton.visible)
            return
        thumbnails.hide()
        overflowLoader.active = true
        if (overflowLoader.item)
            overflowLoader.item.open()
    }
    function closeOverflow() {
        if (overflowLoader.item)
            overflowLoader.item.close()
    }

    // Meta+T: the keyboard goes to the first button
    function takeFocus() {
        currentIndex = buttonCount > 0 ? 0 : -1
        forceActiveFocus(Qt.ShortcutFocusReason)
    }

    function openJumpList(index) {
        const b = buttonAt(index)
        if (!b)
            return
        closeOverflow()
        jumpListLoader.active = true
        const menu = jumpListLoader.item
        if (!menu)
            return
        menu.controller = controller
        menu.index = index
        menu.title = b.title
        menu.isLauncher = b.isLauncher
        menu.childCount = b.childCount
        // an app of the "..." flyout has no place of its own on the taskbar
        menu.visualParent = index < visibleCount ? b : overflowButton
        menu.open()
    }

    activeFocusOnTab: true
    implicitHeight: vertical ? rowWidth : ShellTokens.taskbarHeight
    implicitWidth: vertical ? ShellTokens.taskbarHeight : 0
    Accessible.role: Accessible.ToolBar
    Accessible.name: i18nd("raye_shell_taskbar", "Running apps")

    Keys.onPressed: event => {
        const last = Math.max(0, visibleCount - 1)
        switch (event.key) {
        case Qt.Key_Left:
        case Qt.Key_Up:
            if ((event.key === Qt.Key_Up) !== vertical)
                return
            currentIndex = currentIndex <= 0 ? last : currentIndex - 1
            break
        case Qt.Key_Right:
        case Qt.Key_Down:
            if ((event.key === Qt.Key_Down) !== vertical)
                return
            currentIndex = currentIndex >= last ? 0 : currentIndex + 1
            break
        case Qt.Key_Home:
            currentIndex = 0
            break
        case Qt.Key_End:
            currentIndex = last
            break
        case Qt.Key_Return:
        case Qt.Key_Enter:
        case Qt.Key_Space:
            click(currentIndex, "left", (event.modifiers & Qt.ShiftModifier) !== 0, false)
            break
        case Qt.Key_Menu:
            openJumpList(currentIndex)
            break
        case Qt.Key_F10:
            if (event.modifiers & Qt.ShiftModifier)
                openJumpList(currentIndex)
            else
                return
            break
        case Qt.Key_Escape:
            currentIndex = -1
            taskBar.escaped()
            break
        default:
            return
        }
        event.accepted = true
    }
    onActiveFocusChanged: if (!activeFocus) currentIndex = -1

    // the taskbar's own menu (Task Manager, Taskbar settings) on the free
    // space, never Plasma's
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.RightButton
        onClicked: mouse => taskBar.emptyMenuRequested(mouse.x, mouse.y)
    }

    // --- the buttons -------------------------------------------------------
    Item {
        id: row
        x: taskBar.vertical ? 0 : taskBar.rowX
        width: taskBar.vertical ? parent.width : taskBar.rowWidth
        height: taskBar.vertical ? taskBar.rowWidth : parent.height
        Behavior on x { NumberAnimation { duration: ShellTokens.durationNormal; easing: Motion.pointToPoint } }

        Repeater {
            id: repeater
            model: taskBar.model

            delegate: TaskButton {
                id: taskButton
                required property int index
                required property var model

                property real dragOffset: 0
                // where it shows: its place, or one over while another is dragged past it
                readonly property int slot: Logic.shiftedSlot(index, taskBar.dragFrom, taskBar.dragTo)

                // Dragged sideways it follows the pointer exactly, by a shift
                // on top of its place (its x does not move, so nothing eases
                // it); the others slide once to make room as it passes their
                // middle.
                readonly property real shift: dragging ? dragOffset
                                                       : index === taskBar.landIndex ? taskBar.landOffset : 0
                readonly property real place: Logic.startOf(slot, Logic.shownSteps(taskBar.layout.steps, taskBar.dragFrom, taskBar.dragTo),
                                                            taskBar.layout.pitch)
                // the way to the next button: an app with no window keeps to its icon
                readonly property bool iconOnly: isLauncher && taskBar.layout.steps !== null
                readonly property real step: taskBar.layout.steps ? taskBar.layout.steps[index] || taskBar.layout.pitch : taskBar.layout.pitch
                // its size along the bar, and across it
                readonly property real alongSize: taskBar.windows10 ? step - (labelShown ? 2 : 0)
                                                : iconOnly ? step - (taskBar.windows7 ? 2 : 4) : taskBar.layout.buttonWidth
                readonly property real acrossSize: taskBar.windows10 ? taskBar.acrossLength : taskBar.windows7 ? taskBar.acrossLength - 4 : taskBar.small ? ShellTokens.buttonSmallSize : ShellTokens.buttonSize
                edge: taskBar.edge
                x: taskBar.vertical ? Math.round((row.width - width) / 2) : place
                y: taskBar.vertical ? place : Math.round((row.height - height) / 2)
                transform: Translate { x: taskBar.vertical ? 0 : taskButton.shift; y: taskBar.vertical ? taskButton.shift : 0 }
                z: dragging || index === taskBar.landIndex ? 1 : 0
                width: taskBar.vertical ? acrossSize : alongSize
                height: taskBar.vertical ? alongSize : acrossSize
                // the panel window ends the reach: generous on purpose
                reachX: taskBar.vertical ? ShellTokens.taskbarHeight : Math.max(0, (step - width) / 2)
                reachY: taskBar.vertical ? Math.max(0, (taskBar.layout.pitch - height) / 2) : ShellTokens.taskbarHeight
                visible: index < taskBar.visibleCount
                Behavior on x {
                    enabled: !taskBar.settling && !taskBar.vertical
                    NumberAnimation { duration: ShellTokens.durationFast; easing: Motion.pointToPoint }
                }
                Behavior on y {
                    enabled: !taskBar.settling && taskBar.vertical
                    NumberAnimation { duration: ShellTokens.durationFast; easing: Motion.pointToPoint }
                }

                title: model.display || model.AppName || ""
                iconSource: model.decoration || ""
                isLauncher: !!model.IsLauncher
                isStartup: !!model.IsStartup
                isActive: !!model.IsActive
                isMinimized: !!model.IsMinimized
                demandsAttention: !!model.IsDemandingAttention
                childCount: model.ChildCount || 0
                small: taskBar.small
                windows10: taskBar.windows10
                windows7: taskBar.windows7
                retro: taskBar.retro
                labelShown: taskBar.labels && !iconOnly
                flashing: taskBar.settings.flashing
                count: taskBar.settings.badges ? (taskBar.badgeCounts[Logic.appKey(model.LauncherUrlWithoutIcon, model.AppId)] || 0) : 0
                keyboardCurrent: taskBar.activeFocus && taskBar.currentIndex === index

                onClicked: (mouseButton, shift, ctrl) => {
                    thumbnails.hide()
                    taskBar.click(index, mouseButton, shift, ctrl)
                }
                onContextMenuRequested: {
                    thumbnails.hide()
                    taskBar.openJumpList(index)
                }
                onDragHeld: if (!isLauncher) taskBar.trigger(index, "activate")
                onFilesDropped: urls => { if (taskBar.controller) taskBar.controller.openUrls(index, urls) }
                onMoving: (dx, px) => {
                    dragOffset = Logic.clampedShift(index, dx, taskBar.layout.pitch, taskBar.visibleCount, taskBar.layout.steps)
                    taskBar.dragFrom = index
                    taskBar.dragTo = Logic.dragSlot(index, taskBar.dragTo, px, taskBar.layout.pitch,
                                                    taskBar.layout.buttonWidth, taskBar.visibleCount, taskBar.layout.steps)
                }
                onMoveRequested: dx => taskBar.drop(index, dx)
                // the window manager learns where this button is, for the
                // minimize animation into it
                function publishGeometry() {
                    if (typeof taskBar === "undefined" || !taskBar || !taskBar.controller)
                        return
                    if (typeof taskBar.controller.publishGeometry === "function")
                        taskBar.controller.publishGeometry(index, taskButton)
                }
                onXChanged: Qt.callLater(publishGeometry)
                onYChanged: Qt.callLater(publishGeometry)
                onWidthChanged: Qt.callLater(publishGeometry)
                onVisibleChanged: Qt.callLater(publishGeometry)
                Component.onCompleted: Qt.callLater(publishGeometry)
                // a drag that ends without a drop (the grab was taken away)
                onDraggingChanged: if (!dragging && taskBar.dragFrom === index) {
                    taskBar.dragFrom = -1
                    taskBar.dragTo = -1
                    dragOffset = 0
                }

                onHoveredChanged: {
                    if (hovered)
                        thumbnails.hover(taskButton)
                    else
                        thumbnails.leave(taskButton)
                }

                RayeTooltip {
                    // running apps get the hover preview instead
                    visible: taskButton.hovered && !taskButton.pressed && !taskBar.menuOpen
                             && (!thumbnails.available || taskButton.isLauncher)
                             && !taskButton.labelShown && taskButton.title !== ""
                    text: taskButton.title
                }
            }
        }

        // "..." when the buttons do not all fit
        PanelButton {
            id: overflowButton
            objectName: "overflowButton"
            readonly property int hiddenCount: taskBar.buttonCount - taskBar.visibleCount
            visible: taskBar.overflowing && hiddenCount > 0
            x: taskBar.vertical ? Math.round((row.width - width) / 2) : Logic.startOf(taskBar.visibleCount, taskBar.layout.steps, taskBar.layout.pitch)
            y: taskBar.vertical ? taskBar.visibleCount * taskBar.layout.pitch : Math.round((row.height - height) / 2)
            width: taskBar.windows10 && !taskBar.vertical ? Logic.overflowPitch : taskBar.small ? ShellTokens.buttonSmallSize : ShellTokens.buttonSize
            height: taskBar.windows10 && !taskBar.vertical ? row.height : width
            // half the gap between two buttons: a button with a window's name
            // is far wider than this one, and keeps its own clicks
            // (in the Windows 10 look they touch, but for 2 px beside names)
            readonly property real alongReach: taskBar.windows10 ? (taskBar.layout.labels ? 1 : 0)
                                                                 : Math.max(0, (taskBar.layout.pitch - taskBar.layout.buttonWidth) / 2)
            reachLeft: taskBar.vertical ? ShellTokens.taskbarHeight : alongReach
            reachRight: reachLeft
            reachTop: taskBar.vertical ? alongReach : ShellTokens.taskbarHeight
            reachBottom: reachTop
            selected: taskBar.overflowOpened
            text: i18nd("raye_shell_taskbar", "Show more apps")
            toolTipText: taskBar.overflowOpened ? "" : text
            // asked at the press, which may close the flyout by itself: the
            // same click must not open it again
            property bool wasOpen: false
            onPressed: wasOpen = taskBar.overflowOpened
            onClicked: {
                if (wasOpen || taskBar.overflowOpened)
                    taskBar.closeOverflow()
                else
                    taskBar.openOverflow()
                wasOpen = false
            }

            Text {
                anchors.centerIn: parent
                text: "…"
                color: ShellTokens.taskbarText
                font.family: "Inter"
                font.pixelSize: 18
                font.weight: Font.DemiBold
            }
        }
    }

    // the apps behind the "..." button
    Loader {
        id: overflowLoader
        objectName: "overflowLoader"
        // made at the first click
        active: false
        sourceComponent: OverflowFlyout {
            objectName: "overflowFlyout"
            bar: taskBar
            anchorItem: overflowButton
        }
    }

    // hover thumbnails (and the tooltip they replace)
    Loader {
        id: thumbnailLoader
        // made at the first hover
        active: false
        source: "ThumbnailFlyout.qml"
    }
    QtObject {
        id: thumbnails
        readonly property bool available: thumbnailLoader.status !== Loader.Error
                                          && (!thumbnailLoader.item || thumbnailLoader.item.available === true)
        function hover(b) {
            thumbnailLoader.active = true
            if (available && thumbnailLoader.item) {
                thumbnailLoader.item.controller = taskBar.controller
                thumbnailLoader.item.edge = taskBar.edge
                thumbnailLoader.item.hover(b.index, b)
            }
        }
        function leave(b) {
            if (thumbnailLoader.item)
                thumbnailLoader.item.leave(b.index, b)
        }
        function hide() {
            if (thumbnailLoader.item)
                thumbnailLoader.item.hide()
        }
    }

    // the right-click menu
    Loader {
        id: jumpListLoader
        active: false
        source: "JumpList.qml"
    }
}
