// The far right of the taskbar: an 8 px strip that shows the desktop (or
// brings the windows back) on a click. Nothing is drawn until the pointer
// is on it; then a short vertical line fades in. In the Windows 7 look
// it is a wider glass strip that is always drawn; in the Windows 10 look
// the line is always there, along the strip's edge.
import QtQuick
import org.raye.shell

Item {
    id: corner

    // at the bottom end of a taskbar on a side of the screen
    property bool vertical: false

    width: ShellTokens.showDesktopWidth
    // up to the screen's corner
    containmentMask: EdgeReach {
        target: corner
        top: corner.vertical ? 0 : ShellTokens.taskbarHeight
        left: corner.vertical ? ShellTokens.taskbarHeight : 0
        right: ShellTokens.taskbarHeight
        bottom: ShellTokens.taskbarHeight
    }
    Accessible.role: Accessible.Button
    Accessible.name: i18nd("raye_shell_clock", "Show desktop")

    // Windows 7 look: a glass strip, always there, that lights up
    Item {
        objectName: "showDesktopGlass"
        anchors.fill: parent
        visible: ShellTokens.windows7

        Rectangle {
            anchors.fill: parent
            color: Qt.rgba(1, 1, 1, press.pressed ? 0.10 : hover.hovered ? 0.28 : 0.06)
            Behavior on color { ColorAnimation { duration: ShellTokens.durationFast } }
        }
        // the dark and the light line that part it from the clock
        Rectangle {
            width: corner.vertical ? parent.width : 1
            height: corner.vertical ? 1 : parent.height
            color: ShellTokens.glassRim
        }
        Rectangle {
            x: corner.vertical ? 0 : 1
            y: corner.vertical ? 1 : 0
            width: corner.vertical ? parent.width : 1
            height: corner.vertical ? 1 : parent.height
            color: ShellTokens.glassEdge
        }
    }

    Rectangle {
        objectName: "line"
        readonly property bool edge: ShellTokens.windows10
        visible: !ShellTokens.windows7
        x: edge ? 0 : Math.round((parent.width - width) / 2)
        y: edge ? 0 : Math.round((parent.height - height) / 2)
        width: corner.vertical ? (edge ? parent.width : 16) : 1
        height: corner.vertical ? 1 : edge ? parent.height : 16
        color: Qt.alpha(ShellTokens.taskbarText, 0.3)
        opacity: edge || hover.hovered ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: ShellTokens.durationFast } }
    }

    HoverHandler { id: hover }
    TapHandler {
        id: press
        onTapped: Launcher.invokeShortcut("kwin", "Show Desktop")
    }
}
