import QtQuick
import org.kde.kirigami as Kirigami
import org.raye.shell

Item {
    id: row

    property int volume: 0
    property bool muted: false

    readonly property alias pressed: slider.pressed

    signal moved(int value)
    signal muteClicked()

    implicitHeight: 32

    PanelButton {
        id: speaker
        objectName: "muteApp"
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter
        width: 32
        height: 32
        onTaskbar: false
        toolTipText: row.muted ? i18nd("raye_shell_taskbar", "Unmute") : i18nd("raye_shell_taskbar", "Mute")
        onClicked: row.muteClicked()
        Kirigami.Icon {
            anchors.centerIn: parent
            width: 16
            height: 16
            source: row.muted || row.volume === 0 ? "audio-volume-muted-symbolic" : "audio-volume-high-symbolic"
            color: ShellTokens.text
            isMask: true
        }
    }
    RayeSlider {
        id: slider
        objectName: "appVolume"
        anchors.left: speaker.right
        anchors.leftMargin: 4
        anchors.right: percent.left
        anchors.rightMargin: 4
        anchors.verticalCenter: parent.verticalCenter
        from: 0
        to: 100
        stepSize: 1
        Accessible.name: i18nd("raye_shell_taskbar", "Volume")
        onMoved: row.moved(Math.round(value))
        Binding on value {
            when: !slider.pressed
            value: row.volume
            // a key presses the slider too: it goes on from where it is
            restoreMode: Binding.RestoreNone
        }
    }
    Text {
        id: percent
        objectName: "appVolumePercent"
        anchors.right: parent.right
        anchors.rightMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        width: 36
        horizontalAlignment: Text.AlignRight
        text: i18ndc("raye_shell_taskbar", "volume in percent", "%1%", slider.pressed ? Math.round(slider.value) : row.volume)
        color: ShellTokens.text
        font: ShellTokens.caption
        textFormat: Text.PlainText
    }
}
