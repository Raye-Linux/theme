// SPDX-License-Identifier: GPL-3.0-or-later
// What the taskbar is painted with, per look: Raye's flat shade in the
// Windows 11 and Windows 10 looks, blue glass with a light line along its
// inner edge in the Windows 7 look, plain blue in the retro one. Without
// blur the shade is opaque; the glass keeps its gloss then, so the bar stays
// blue behind a maximised window.
//
//   BarBackground { anchors.fill: parent; edge: "bottom"; frosted: blur.active }
import QtQuick
import org.raye.ui
import org.raye.shell

Item {
    id: bar

    // the screen edge the bar sits on: "bottom", "top", "left" or "right"
    property string edge: "bottom"
    // the blur behind the bar is really there
    property bool frosted: false

    // the bar floats: it no longer spans its window, and gets round corners
    readonly property bool afloat: Window.window !== null && (vertical ? height < Window.window.height : width < Window.window.width)
    readonly property real radius: afloat ? Tokens.radiusOverlay : 0

    readonly property bool glass: ShellTokens.windows7
    readonly property bool vertical: edge === "left" || edge === "right"
    // the bar's inner edge is at the start (top or left) of the item
    readonly property bool innerAtStart: edge === "bottom" || edge === "right"

    Rectangle {
        objectName: "barShade"
        anchors.fill: parent
        radius: bar.radius
        color: bar.glass ? (bar.frosted ? Qt.alpha(ShellTokens.glassTint, ShellTokens.glassBarAlpha) : ShellTokens.glassSolid)
                         : (bar.frosted ? ShellTokens.taskbar : ShellTokens.taskbarSolid)
    }

    Loader {
        objectName: "barRetro"
        anchors.fill: parent
        active: ShellTokens.retro
        sourceComponent: Rectangle {
            radius: bar.radius
            // from the inner edge to the edge of the screen
            gradient: Gradient {
                orientation: bar.vertical ? Gradient.Horizontal : Gradient.Vertical
                GradientStop { position: bar.innerAtStart ? 0.00 : 1.00; color: ShellTokens.retroBar[0] }
                GradientStop { position: bar.innerAtStart ? 0.10 : 0.90; color: ShellTokens.retroBar[1] }
                GradientStop { position: bar.innerAtStart ? 0.85 : 0.15; color: ShellTokens.retroBar[2] }
                GradientStop { position: bar.innerAtStart ? 1.00 : 0.00; color: Qt.darker(ShellTokens.retroBar[2], 1.25) }
            }
        }
    }

    // the gloss: light on the half towards the desktop
    Rectangle {
        objectName: "barGloss"
        topLeftRadius: x === 0 && y === 0 ? bar.radius : 0
        topRightRadius: x + width === bar.width && y === 0 ? bar.radius : 0
        bottomLeftRadius: x === 0 && y + height === bar.height ? bar.radius : 0
        bottomRightRadius: x + width === bar.width && y + height === bar.height ? bar.radius : 0
        visible: bar.glass
        x: bar.vertical && !bar.innerAtStart ? parent.width / 2 : 0
        y: !bar.vertical && !bar.innerAtStart ? parent.height / 2 : 0
        width: bar.vertical ? parent.width / 2 : parent.width
        height: bar.vertical ? parent.height : parent.height / 2
        gradient: Gradient {
            orientation: bar.vertical ? Gradient.Horizontal : Gradient.Vertical
            GradientStop { position: 0.0; color: Qt.rgba(1, 1, 1, bar.innerAtStart ? 0.26 : 0.08) }
            GradientStop { position: 1.0; color: Qt.rgba(1, 1, 1, bar.innerAtStart ? 0.08 : 0.26) }
        }
    }

    // the dark rim, then the light line, along the inner edge
    Repeater {
        model: bar.glass ? 2 : 0

        Rectangle {
            required property int index
            objectName: index === 0 ? "barRim" : "barEdge"
            color: index === 0 ? ShellTokens.glassRim : ShellTokens.glassEdge
            x: !bar.vertical ? bar.radius : bar.innerAtStart ? index : bar.width - 1 - index
            y: bar.vertical ? bar.radius : bar.innerAtStart ? index : bar.height - 1 - index
            width: bar.vertical ? 1 : bar.width - 2 * bar.radius
            height: bar.vertical ? bar.height - 2 * bar.radius : 1
        }
    }
}
