// Sizes and places the window of the notification centre. The centre is
// laid out for the room of the clock's screen before the window shows, and
// the window is given its size here: a Plasma dialog does not follow its
// main item while hidden, and once resized it stops following it at all, so
// a centre last opened on a taller screen came up at the old size.
import QtQuick
import org.raye.shell

import "clocklogic.js" as Logic

QtObject {
    property var window
    // the window's main item, the centre's parent
    property Item holder
    property Item centre
    // from the screen's right edge and from the taskbar
    property int edge: ShellTokens.flyoutGap
    // the screen edge the taskbar is on, and how thick it is
    property string barEdge: "bottom"
    property int thickness: ShellTokens.taskbarHeight
    // the height the window was last given
    property int asked: 0

    // The room for the cards in a window that got less height than it was
    // given; 0 when it has it all. The window may be shorter than the centre
    // on purpose: a margin that would lie on the taskbar is cut off.
    function roomInShorterWindow() {
        if (window.height <= 0 || window.height + 1 >= asked)
            return 0
        return Math.max(300, window.height + (Math.ceil(centre.height) - asked) - 2 * centre.margin)
    }

    function open(screenRect, panelTop, area) {
        if (barEdge !== "bottom") {
            // the room is the whole screen beside or under the bar
            const f = BarEdge.free(barEdge, screenRect, thickness)
            centre.prepare(Logic.centreRoom(f, f.y + f.height, area, edge))
        } else {
            centre.prepare(Logic.centreRoom(screenRect, panelTop, area, edge))
        }
        fit(screenRect, panelTop)
    }

    // the centre changed height while open (a notification came or went)
    function fit(screenRect, panelTop) {
        if (barEdge !== "bottom") {
            const m = centre.margin
            const w = Math.ceil(centre.width), h = Math.ceil(centre.height)
            const at = BarEdge.place(barEdge, screenRect, thickness, edge, w - 2 * m, h - 2 * m, "end", null, edge)
            // the part of the shadow's margin that would lie on the taskbar
            const cut = Math.max(0, m - edge)
            const left = barEdge === "left" ? cut : 0, top = barEdge === "top" ? cut : 0
            centre.x = -left
            centre.y = -top
            holder.width = w - (barEdge === "top" ? 0 : cut)
            holder.height = h - top
            asked = holder.height
            window.width = holder.width
            window.height = holder.height
            window.x = at.x - m + left
            window.y = at.y - m + top
            return
        }
        centre.x = 0
        centre.y = 0
        const g = Logic.centreGeometry(screenRect, panelTop, centre.width, centre.height, centre.margin, edge)
        holder.width = g.width
        holder.height = g.height
        asked = g.height
        window.width = g.width
        window.height = g.height
        window.x = g.x
        window.y = g.y
    }
}
