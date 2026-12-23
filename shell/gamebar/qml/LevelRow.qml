// A level of the bar: the glyph mutes, the slider moves, the number says.
import QtQuick
import org.kde.kirigami as Kirigami
import org.raye.shell

Item {
    id: row

    property string iconName
    property string label
    property string muteText
    property int value: 0
    property bool muted: false

    signal moved(int value)
    signal muteClicked()

    implicitHeight: 36

    PanelButton {
        id: glyph
        objectName: "mute"
        width: 32
        height: 32
        anchors.verticalCenter: parent.verticalCenter
        onTaskbar: false
        toolTipText: row.muteText
        onClicked: row.muteClicked()
        Kirigami.Icon {
            anchors.centerIn: parent
            width: 16
            height: 16
            source: row.iconName
            color: ShellTokens.text
            isMask: true
        }
    }
    RayeSlider {
        id: slider
        objectName: "slider"
        anchors.left: glyph.right
        anchors.leftMargin: 6
        anchors.right: number.left
        anchors.rightMargin: 6
        anchors.verticalCenter: parent.verticalCenter
        from: 0
        to: 100
        stepSize: 1
        opacity: row.muted ? 0.45 : 1
        Accessible.name: row.label
        onMoved: row.moved(Math.round(value))
        Binding on value {
            when: !slider.pressed
            value: row.value
            // a key presses the slider too: it goes on from where it is
            restoreMode: Binding.RestoreNone
        }
    }
    Text {
        id: number
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        width: 32
        horizontalAlignment: Text.AlignRight
        text: row.value
        font: ShellTokens.caption
        color: ShellTokens.textSecondary
        Accessible.ignored: true
    }
}
