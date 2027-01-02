// The menu of the network, sound and battery button: the settings behind its
// three glyphs, then Task Manager and the taskbar's settings, which every
// menu of the taskbar ends with.
import QtQuick
import org.raye.ui
import org.raye.shell

PanelMenu {
    id: menu

    signal openSettings(string page)
    signal openTaskManager()

    RayeMenuItem {
        text: i18nd("raye_shell_quicksettings", "Network and internet settings")
        icon.name: "network-wired-symbolic"
        onTriggered: menu.openSettings("network")
    }
    RayeMenuItem {
        text: i18nd("raye_shell_quicksettings", "Sound settings")
        icon.name: "audio-volume-high-symbolic"
        onTriggered: menu.openSettings("system/sound")
    }
    RayeMenuItem {
        text: i18nd("raye_shell_quicksettings", "Power and battery settings")
        icon.name: "battery-080-symbolic"
        onTriggered: menu.openSettings("system/power")
    }
    RayeMenuSeparator {}
    RayeMenuItem {
        text: i18nd("raye_shell_quicksettings", "Task Manager")
        icon.name: "utilities-system-monitor"
        onTriggered: menu.openTaskManager()
    }
    RayeMenuItem {
        text: i18nd("raye_shell_quicksettings", "Taskbar settings")
        icon.name: "configure"
        onTriggered: menu.openSettings("personalization/taskbar")
    }
}
