// The button on the taskbar: network, volume and battery as one rounded
// pill, one hover target. Click opens quick settings, the wheel changes
// the volume, like Windows.
import QtQuick
import org.kde.kirigami as Kirigami
import org.raye.shell

import "quicklogic.js" as Logic

PanelButton {
    id: pill

    property QtObject backend
    // on a taskbar on a side of the screen the glyphs are stacked
    property bool vertical: ShellTokens.barVertical

    readonly property string volumeIcon: Logic.volumeIcon(backend ? backend.volume : 0, backend ? backend.muted : true)
    readonly property string batteryIcon: backend ? Logic.batteryIcon(backend.batteryPercent, backend.charging) : ""

    property bool showBatteryPercent: ShellSettings.batteryPercent

    implicitWidth: vertical ? ShellTokens.buttonSize : glyphs.implicitWidth + 2 * 8
    implicitHeight: vertical ? glyphs.implicitHeight + 2 * 8 : ShellTokens.trayButtonSize
    // across the whole bar, and the 4 px to the buttons on each side
    reachLeft: vertical ? ShellTokens.taskbarHeight : 4
    reachRight: reachLeft
    reachTop: vertical ? 4 : ShellTokens.taskbarHeight
    reachBottom: reachTop
    // no tooltip over the open panel
    toolTipText: backend && !selected ? Logic.joinLines([
        backend.networkText,
        backend.volumeAvailable ? (backend.muted ? i18nd("raye_shell_quicksettings", "Sound off")
                                                 : i18nd("raye_shell_quicksettings", "Volume: %1%", backend.volume)) : "",
        backend.hasBattery ? i18nd("raye_shell_quicksettings", "Battery: %1%", backend.batteryPercent) : "",
    ]) : ""
    Accessible.name: i18nd("raye_shell_quicksettings", "Quick settings")
    Accessible.description: toolTipText

    Grid {
        id: glyphs
        anchors.centerIn: parent
        // one column on a side, else one row of what shows (a Grid adds
        // a spacing for a column it does not fill)
        columns: pill.vertical ? 1 : Math.max(1, visibleChildren.length)
        spacing: 8

        Kirigami.Icon {
            objectName: "networkGlyph"
            width: 16
            height: 16
            source: pill.backend ? pill.backend.networkIcon : ""
            color: ShellTokens.taskbarText
            isMask: true
        }
        Kirigami.Icon {
            objectName: "volumeGlyph"
            width: 16
            height: 16
            visible: pill.backend && pill.backend.volumeAvailable
            source: pill.volumeIcon
            color: ShellTokens.taskbarText
            isMask: true
        }
        Kirigami.Icon {
            objectName: "batteryGlyph"
            width: 16
            height: 16
            visible: pill.backend && pill.backend.hasBattery
            source: pill.batteryIcon
            color: ShellTokens.taskbarText
            isMask: true
        }
        Text {
            objectName: "batteryText"
            visible: pill.showBatteryPercent && !!pill.backend && pill.backend.hasBattery
            // on a side there is only the button's width
            width: pill.vertical ? 16 : implicitWidth
            height: 16
            fontSizeMode: pill.vertical ? Text.HorizontalFit : Text.FixedSize
            minimumPointSize: 5
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            text: pill.backend ? pill.vertical ? pill.backend.batteryPercent
                                               : i18nd("raye_shell_quicksettings", "%1%", pill.backend.batteryPercent) : ""
            font: ShellTokens.caption
            color: ShellTokens.taskbarText
            Accessible.ignored: true
        }
    }

    WheelHandler {
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        onWheel: event => {
            if (pill.backend && pill.backend.volumeAvailable)
                pill.backend.setVolume(Logic.wheelVolume(pill.backend.volume, event.angleDelta.y))
        }
    }
}
