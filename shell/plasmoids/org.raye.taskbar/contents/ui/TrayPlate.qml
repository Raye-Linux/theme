// SPDX-License-Identifier: GPL-3.0-or-later
// The retro look's lighter end of the bar, under the icons and the clock.
// It stands after the row of apps and goes past the end of the panel, whose
// window cuts it: the applets that follow are drawn over it.
import QtQuick
import org.raye.shell

Rectangle {
    id: plate

    objectName: "trayPlate"
    width: Window.window ? Window.window.width : 0
    gradient: Gradient {
        GradientStop { position: 0.00; color: ShellTokens.retroTray[0] }
        GradientStop { position: 0.10; color: ShellTokens.retroTray[1] }
        GradientStop { position: 0.85; color: ShellTokens.retroTray[2] }
        GradientStop { position: 1.00; color: Qt.darker(ShellTokens.retroTray[2], 1.25) }
    }

    // the groove between the two blues
    Rectangle {
        width: 1
        height: parent.height
        color: Qt.darker(ShellTokens.retroBar[2], 1.35)
    }
    Rectangle {
        x: 1
        width: 1
        height: parent.height
        color: Qt.alpha(ShellTokens.retroTray[0], 0.8)
    }
}
