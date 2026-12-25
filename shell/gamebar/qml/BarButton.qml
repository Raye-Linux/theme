// A wide button of the bar: a glyph and what it does. In a look with glossy
// keys (Tokens.glossy) it is such a key.
import QtQuick
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import org.raye.ui
import org.raye.shell

T.AbstractButton {
    id: control

    // on: the recording that runs
    property bool on: false

    implicitHeight: 40
    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    opacity: enabled ? 1 : 0.45
    Accessible.name: text

    // the key of the look, or null
    readonly property var keyFace: !Tokens.glossy ? null
        : on ? ShellTokens.accentGloss : Tokens.face(false, enabled, hovered, down)

    background: Rectangle {
        radius: ShellTokens.radiusButton
        color: control.on ? ShellTokens.accent
             : control.keyFace ? "transparent"
             : control.down ? ShellTokens.pressFill
             : control.hovered ? ShellTokens.selectedFill : ShellTokens.hoverFill
        border.width: control.on || control.keyFace ? 0 : 1
        border.color: ShellTokens.separator
        Loader {
            active: control.keyFace !== null
            anchors.fill: parent
            sourceComponent: GlossFace {
                objectName: "barKey"
                face: control.keyFace
                radius: ShellTokens.radiusButton
            }
        }
        FocusRing {
            radius: ShellTokens.radiusButton
            target: control
        }
    }
    contentItem: Item {
        Row {
            anchors.centerIn: parent
            spacing: 8
            Kirigami.Icon {
                anchors.verticalCenter: parent.verticalCenter
                width: 16
                height: 16
                source: control.icon.name
                color: label.color
                isMask: true
            }
            Text {
                id: label
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, control.width - 40)
                elide: Text.ElideRight
                text: control.text
                font: ShellTokens.body
                color: control.on ? ShellTokens.textOnAccent : control.keyFace?.text ?? ShellTokens.text
            }
        }
    }
}
