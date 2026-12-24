// The end of the taskbar: the clock with the bell, and the strip that shows
// the desktop. In the Windows 10 look the bell is a button of its own after
// the clock. It knows nothing of Plasma: the applet (main.qml), or another
// shell, gives it the time and the counts and answers its signals.
import QtQuick
import org.raye.shell

Item {
    id: area

    property bool vertical: ShellTokens.barVertical
    property date now: new Date()
    property bool twentyFour: true
    property int unreadCount: 0
    property bool doNotDisturb: false
    // 0 to 1 while a Focus session runs, -1 otherwise
    property real focusFraction: -1
    // the clock's flyout, and its menu, are open
    property bool centreOpen: false
    property bool actionCenterOpen: false
    property bool menuOpen: false
    property string longDate: ""
    // the bell is a button of its own: this taskbar has an Action Center
    // (the Windows 10 look, on a bar along the bottom)
    property bool bellApart: false
    // nothing stands after the clock on the bar: it has the corner
    property bool last: true
    // the clock tells its flyout where the taskbar starts
    readonly property alias button: clockButton
    // off in the 7 and retro looks, unless the person wants it
    property bool bellWanted: ShellSettings.bell
    readonly property bool bellButton: bellApart && bellWanted

    signal clockClicked()
    signal bellClicked()
    signal menuRequested(Item button)

    implicitWidth: vertical ? clockButton.implicitWidth : clockButton.implicitWidth + bellLoader.width + (corner.visible ? corner.width : 0)
    implicitHeight: vertical ? clockButton.implicitHeight + (corner.visible ? corner.height : 0) : clockButton.implicitHeight

    ClockButton {
        id: clockButton
        vertical: area.vertical
        x: area.vertical ? Math.round((parent.width - width) / 2) : 0
        y: area.vertical ? 0 : Math.round((parent.height - height) / 2)
        now: area.now
        twentyFour: area.twentyFour
        showSeconds: ShellSettings.clockShowSeconds
        showDate: ShellSettings.clockShowDate
        dateStyle: ShellSettings.clockDateFormat
        oneLine: ShellSettings.clockLines === "one"
        bellShown: area.bellWanted && !area.bellApart
        // the flyout has the notifications on it, unless the bell is apart
        unreadCount: area.centreOpen && !area.bellApart ? 0 : area.unreadCount
        doNotDisturb: area.doNotDisturb
        focusFraction: area.focusFraction
        selected: area.centreOpen || area.menuOpen
        longDate: area.longDate
        // the bottom edge of the screen, and the corner when the strip
        // that shows the desktop is off
        reachTop: area.vertical ? 0 : ShellTokens.taskbarHeight
        reachBottom: area.vertical ? (corner.visible || !area.last ? 0 : ShellTokens.taskbarHeight) : ShellTokens.taskbarHeight
        reachLeft: area.vertical ? ShellTokens.taskbarHeight : 0
        reachRight: area.vertical || (area.last && !corner.visible && !area.bellButton) ? ShellTokens.taskbarHeight : 0
        onClicked: area.clockClicked()

        MouseArea {
            anchors.fill: parent
            anchors.topMargin: -clockButton.reachTop
            anchors.bottomMargin: -clockButton.reachBottom
            anchors.rightMargin: -clockButton.reachRight
            acceptedButtons: Qt.RightButton
            onClicked: area.menuRequested(clockButton)
        }
    }

    Loader {
        id: bellLoader
        active: area.bellButton
        x: clockButton.width
        width: active ? 48 : 0
        height: parent.height
        sourceComponent: NotificationsButton {
            selected: area.actionCenterOpen
            onClicked: area.bellClicked()
            unreadCount: area.unreadCount
            doNotDisturb: area.doNotDisturb
            focusFraction: area.focusFraction
            reachTop: ShellTokens.taskbarHeight
            reachBottom: ShellTokens.taskbarHeight
            reachRight: corner.visible || !area.last ? 0 : ShellTokens.taskbarHeight
        }
    }

    // "Select the far corner of the taskbar to show the desktop": a
    // thin strip at the very end, a line shows on hover
    ShowDesktopCorner {
        id: corner
        visible: area.last && ShellSettings.showDesktopCorner
        vertical: area.vertical
        x: area.vertical ? 0 : clockButton.width + bellLoader.width
        y: area.vertical ? clockButton.y + clockButton.height : 0
        width: area.vertical ? parent.width : ShellTokens.showDesktopWidth
        height: area.vertical ? ShellTokens.showDesktopWidth : parent.height
    }
}
