// A menu of the taskbar (an app's right-click menu, the taskbar's own,
// the clock's): the rows of a RayeMenu on the Raye acrylic, in a window
// of its own placed above the bar, centred over a point, the flyout gap
// above the taskbar, as Windows draws them. (A RayeMenu opened from the
// panel's window lands on the bar itself.)
//
//   PanelMenu {
//       id: menu
//       RayeMenuItem { text: i18nd("raye_shell_x", "Task Manager"); onTriggered: ... }
//       RayeMenuSeparator {}
//   }
//   ... menu.open(button, button.width / 2)
//
// Rows made later go in with addItem(); clear() takes them all away.
// Up, Down, Home, End, Return and Escape work as in a menu.
import QtQuick
import QtQuick.Templates as T
import org.kde.plasma.core as PlasmaCore
import org.raye.ui
import org.raye.shell

Item {
    id: panelMenu

    default property alias rows: column.data
    readonly property bool opened: window.visible
    // the height of the rows on their surface, which the window takes
    readonly property real contentHeight: frame.implicitHeight
    readonly property real contentWidth: frame.implicitWidth
    property int currentIndex: -1
    // rows already set up (width, highlight, closing on a click)
    property var known: []

    signal closed()

    Component.onDestruction: window.visible = false

    function addItem(item) {
        item.parent = column
    }

    // destroy() only happens later: out of the column now, or the rows of
    // the last opening still count when the new ones are measured and the
    // menu opens twice as tall as what it shows
    function clear() {
        for (let i = column.children.length - 1; i >= 0; --i) {
            const r = column.children[i]
            r.parent = null
            r.destroy()
        }
        known = []
        currentIndex = -1
    }

    // where the menu goes: the centre of its bottom edge, and the screen
    property point bottomCentre
    property rect screenRect
    // the point given to open() is the menu's left edge, not its centre
    // (the quick link menu lines up with the Start button)
    property bool fromLeft: false
    // the edge of the taskbar the menu opens from, and the item it opens
    // over (screen coordinates), for a taskbar that is not at the bottom
    property string edge: ShellTokens.barEdge
    property var anchorRect: ({ x: 0, y: 0, width: 0, height: 0 })

    // opened at a point (the pointer on the desktop), not over the taskbar
    property bool atPoint: false

    function open(item, at) {
        atPoint = false
        const xAt = at === undefined ? item.width / 2 : at
        const p = item.mapToGlobal(xAt, 0)
        bottomCentre = Qt.point(p.x, p.y - (ShellTokens.taskbarHeight - item.height) / 2 - ShellTokens.flyoutGap)
        const top = item.mapToGlobal(0, 0)
        anchorRect = BarEdge.vertical(edge) ? { x: top.x, y: top.y, width: item.width, height: item.height }
                                            : { x: p.x, y: top.y, width: 0, height: item.height }
        show(item)
    }

    // the menu's corner at a point of the item, as a right-click opens it
    function openAt(item, x, y) {
        atPoint = true
        const p = item.mapToGlobal(x, y)
        anchorRect = { x: p.x, y: p.y, width: 0, height: 0 }
        show(item)
    }

    function show(item) {
        currentIndex = -1
        // the part of the screen panels leave free, so the menu never runs
        // past an edge or under the taskbar
        const area = ActiveOutput.availableArea(item)
        const w = item.Window.window
        screenRect = area.width > 0 ? Qt.rect(area.x, area.y, area.width, area.height)
                   : w && w.screen ? Qt.rect(w.screen.virtualX, w.screen.virtualY, w.screen.width, w.screen.height)
                   : Qt.rect(0, 0, 0, 0)
        // rows just made are only laid out before the next frame: until then
        // the menu has no height, and Wayland ends the shell for a window of 0
        column.forceLayout()
        // the window keeps the size of a longer menu shown before
        column.measure()
        // and a late resize may have left its size on the rows
        frame.width = Qt.binding(() => frame.implicitWidth)
        frame.height = Qt.binding(() => frame.implicitHeight)
        window.width = frame.implicitWidth
        window.height = frame.implicitHeight
        place()
        window.visible = true
        window.requestActivate()
        frame.forceActiveFocus()
        entrance.restart()
    }

    // the rows are laid out a moment after they are made: placed again
    // when the size is known
    function place() {
        if (atPoint) {
            const w = frame.implicitWidth, h = frame.implicitHeight, r = screenRect
            // to the left of the point, or above it, where there is no room
            const left = r.width > 0 && anchorRect.x + w > r.x + r.width ? anchorRect.x - w : anchorRect.x
            const top = r.height > 0 && anchorRect.y + h > r.y + r.height ? anchorRect.y - h : anchorRect.y
            window.x = Math.round(r.width > 0 ? BarEdge.clamp(left, r.x, r.x + r.width - w) : left)
            window.y = Math.round(r.height > 0 ? BarEdge.clamp(top, r.y, r.y + r.height - h) : top)
            return
        }
        if (BarEdge.normal(edge) !== "bottom" && screenRect.width > 0) {
            const at = BarEdge.place(edge, screenRect, ShellTokens.taskbarHeight, ShellTokens.flyoutGap,
                                     frame.implicitWidth, frame.implicitHeight, fromLeft ? "anchorStart" : "anchor", anchorRect, 8)
            window.x = Math.round(BarEdge.clamp(at.x, screenRect.x + ShellTokens.screenGap, screenRect.x + screenRect.width - frame.implicitWidth - ShellTokens.screenGap))
            window.y = Math.round(BarEdge.clamp(at.y, screenRect.y + 8, screenRect.y + screenRect.height - frame.implicitHeight - 8))
            return
        }
        let x = Math.round(fromLeft ? bottomCentre.x : bottomCentre.x - frame.implicitWidth / 2)
        let y = Math.round(bottomCentre.y - frame.implicitHeight)
        if (screenRect.width > 0)
            x = Math.round(BarEdge.clamp(x, screenRect.x + ShellTokens.screenGap, screenRect.x + screenRect.width - frame.implicitWidth - ShellTokens.screenGap))
        if (screenRect.height > 0)
            y = Math.round(BarEdge.clamp(y, screenRect.y + 8, screenRect.y + screenRect.height - frame.implicitHeight - 8))
        window.x = x
        window.y = y
    }

    function close() {
        if (window.visible) {
            window.visible = false
            closed()
        }
    }

    function rowsThatTakeFocus() {
        const out = []
        for (let i = 0; i < column.children.length; ++i) {
            const r = column.children[i]
            if (r.visible && r.enabled && r instanceof T.MenuItem)
                out.push(r)
        }
        return out
    }

    function move(step) {
        const rows = rowsThatTakeFocus()
        if (rows.length === 0)
            return
        let at = rows.indexOf(column.children[currentIndex])
        at = at < 0 ? (step > 0 ? 0 : rows.length - 1) : (at + step + rows.length) % rows.length
        // the list of children is not an array: indexOf() finds nothing in it
        for (let i = 0; i < column.children.length; ++i) {
            if (column.children[i] === rows[at])
                currentIndex = i
        }
    }

    PlasmaCore.Dialog {
        id: window

        location: PlasmaCore.Types.Floating
        // AppletPopup: on Wayland a PopupMenu dialog does not keep the x it
        // is given, and the menu ran past the screen edge
        type: PlasmaCore.Dialog.AppletPopup
        backgroundHints: PlasmaCore.Dialog.NoBackground
        hideOnWindowDeactivate: true
        visible: false
        onVisibleChanged: if (!visible) panelMenu.closed()
        onActiveChanged: if (!active && visible) panelMenu.close()

        mainItem: FocusScope {
            id: frame
            readonly property int padding: Tokens.sizeMenuPadding
            implicitWidth: Math.max(200, Math.ceil(column.widest) + 2 * padding)
            implicitHeight: Math.ceil(column.implicitHeight) + 2 * padding
            width: implicitWidth
            height: implicitHeight
            onActiveFocusChanged: if (!activeFocus && window.visible) panelMenu.close()
            // The window follows the size the rows ask for, never the one the
            // window just gave: with two resizes on their way, each would
            // answer the other for ever.
            onImplicitWidthChanged: {
                if (window.visible) {
                    window.width = implicitWidth
                    panelMenu.place()
                }
            }
            onImplicitHeightChanged: {
                if (window.visible) {
                    window.height = implicitHeight
                    panelMenu.place()
                }
            }

            Keys.onPressed: event => {
                switch (event.key) {
                case Qt.Key_Down: panelMenu.move(1); break
                case Qt.Key_Up: panelMenu.move(-1); break
                case Qt.Key_Home: panelMenu.currentIndex = -1; panelMenu.move(1); break
                case Qt.Key_End: panelMenu.currentIndex = -1; panelMenu.move(-1); break
                case Qt.Key_Return:
                case Qt.Key_Enter:
                case Qt.Key_Space: {
                    const r = column.children[panelMenu.currentIndex]
                    if (r && r.enabled)
                        r.clicked()
                    break
                }
                case Qt.Key_Escape: panelMenu.close(); break
                default: return
                }
                event.accepted = true
            }

            MenuSheet {
                anchors.fill: parent
                focused: true
            }

            Column {
                id: column
                x: frame.padding
                y: frame.padding
                width: frame.width - 2 * frame.padding
                // the widest row as it would like to be
                property real widest: 0

                // a row's label is measured after the row is added
                function measure() {
                    let w = 0
                    for (let i = 0; i < children.length; ++i)
                        w = Math.max(w, children[i].implicitWidth)
                    widest = w
                }

                onChildrenChanged: {
                    measure()
                    for (let i = 0; i < children.length; ++i) {
                        const r = children[i]
                        if (panelMenu.known.indexOf(r) >= 0)
                            continue
                        panelMenu.known.push(r)
                        r.implicitWidthChanged.connect(column.measure)
                        r.width = Qt.binding(() => column.width)
                        if (r instanceof T.MenuItem) {
                            r.highlighted = Qt.binding(() => column.children[panelMenu.currentIndex] === r)
                            r.triggered.connect(panelMenu.close)
                        }
                    }
                }
            }

            ParallelAnimation {
                id: entrance
                NumberAnimation { target: frame; property: "opacity"; from: 0; to: 1; duration: ShellTokens.durationFaster }
                NumberAnimation { target: column; property: "y"; from: frame.padding + ShellTokens.menuSlide; to: frame.padding; duration: ShellTokens.durationFast; easing: Motion.entrance }
            }
        }
    }
}
