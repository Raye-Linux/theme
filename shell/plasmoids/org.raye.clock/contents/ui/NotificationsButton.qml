// The bell as a button of its own, at the end of the taskbar: the Windows
// 10 look keeps the notifications apart from the clock. It opens the
// Action Center (the quick settings applet's window).
import QtQuick
import org.raye.shell

PanelButton {
    id: button
    objectName: "notificationsButton"

    property alias unreadCount: bell.unreadCount
    property alias doNotDisturb: bell.doNotDisturb
    property alias focusFraction: bell.focusFraction

    implicitWidth: 48
    implicitHeight: ShellTokens.trayButtonSize
    toolTipText: bell.unreadCount > 0 ? i18ndp("raye_shell_clock", "%1 new notification", "%1 new notifications", bell.unreadCount)
               : i18nd("raye_shell_clock", "Notifications")

    BellBadge {
        id: bell
        anchors.centerIn: parent
    }
}
