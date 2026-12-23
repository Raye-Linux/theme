// The keys of this desktop, on one card in the middle of the screen: shown at
// an account's first start (raye-hyprland-start --first-start), then by Win+F1.
// Each row names its line of hyprland.conf (bind), which the tests check.
import QtQuick
import QtQuick.Window
import org.raye.ui
import org.raye.shell

Flyout {
    id: sheet

    layerName: "raye-centre"
    content: card
    readonly property bool open: visible

    readonly property var rows: [
        { keys: "Win", bind: "SUPER, SUPER_L", text: i18nd("raye_hyprland_shortcuts", "Start: find and open apps") },
        { keys: "Win + E", bind: "SUPER, E", text: i18nd("raye_hyprland_shortcuts", "Files") },
        { keys: "Win + I", bind: "SUPER, I", text: i18nd("raye_hyprland_shortcuts", "Settings") },
        { keys: "Win + A", bind: "SUPER, A", text: i18nd("raye_hyprland_shortcuts", "Wi-Fi, sound, brightness") },
        { keys: "Win + N", bind: "SUPER, N", text: i18nd("raye_hyprland_shortcuts", "Notifications and calendar") },
        { keys: "Alt + Tab", bind: "ALT, Tab", text: i18nd("raye_hyprland_shortcuts", "Switch window") },
        { keys: "Alt + F4", bind: "ALT, F4", text: i18nd("raye_hyprland_shortcuts", "Close the window") },
        { keys: "Win + ← →", bind: "SUPER, left", text: i18nd("raye_hyprland_shortcuts", "Put the window left or right") },
        { keys: "Win + ↑", bind: "SUPER, up", text: i18nd("raye_hyprland_shortcuts", "Make the window bigger") },
        { keys: "Win + Shift + F", bind: "SUPER SHIFT, F", text: i18nd("raye_hyprland_shortcuts", "Let the window float, or tile it again") },
        { keys: "Win + D", bind: "SUPER, D", text: i18nd("raye_hyprland_shortcuts", "Show the desktop") },
        { keys: "Win + Ctrl + ← →", bind: "SUPER CTRL, left", text: i18nd("raye_hyprland_shortcuts", "Go to the next desktop") },
        { keys: "Win + Shift + S", bind: "SUPER SHIFT, S", text: i18nd("raye_hyprland_shortcuts", "Take a picture of the screen") },
        { keys: "Win + L", bind: "SUPER, L", text: i18nd("raye_hyprland_shortcuts", "Lock") },
        { keys: "Win + F1", bind: "SUPER, F1", text: i18nd("raye_hyprland_shortcuts", "This list") }
    ]

    onOutsideClicked: close()

    Acrylic {
        id: card
        anchors.centerIn: parent
        width: Math.min(560, sheet.width - 48)
        height: Math.min(column.implicitHeight + 48, sheet.height - 96)
        focus: true
        Keys.onEscapePressed: sheet.close()
        Keys.onReturnPressed: sheet.close()

        Flickable {
            x: 24
            y: 24
            width: card.width - 48
            height: card.height - 48
            contentHeight: column.implicitHeight
            clip: true

            Column {
                id: column
                width: parent.width
                spacing: 8

                Text {
                    text: i18nd("raye_hyprland_shortcuts", "Keys of this desktop")
                    color: ShellTokens.text
                    font: ShellTokens.bodyStrong
                }
                Text {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    text: i18nd("raye_hyprland_shortcuts", "Windows line up side by side by themselves. Press Win + F1 to see this list again.")
                    color: ShellTokens.textSecondary
                    font: ShellTokens.body
                }
                Repeater {
                    model: sheet.rows
                    Row {
                        required property var modelData
                        width: column.width
                        spacing: 16
                        Text {
                            width: 170
                            text: modelData.keys
                            color: ShellTokens.text
                            font: ShellTokens.bodyStrong
                        }
                        Text {
                            width: parent.width - 186
                            wrapMode: Text.WordWrap
                            text: modelData.text
                            color: ShellTokens.text
                            font: ShellTokens.body
                        }
                    }
                }
                Rectangle {
                    anchors.right: parent.right
                    width: ok.implicitWidth + 32
                    height: 32
                    radius: ShellTokens.radiusButton
                    color: ShellTokens.accent
                    activeFocusOnTab: true
                    Accessible.role: Accessible.Button
                    Accessible.name: ok.text
                    Keys.onSpacePressed: sheet.close()
                    Text {
                        id: ok
                        anchors.centerIn: parent
                        text: i18nd("raye_hyprland_shortcuts", "Got it")
                        color: ShellTokens.textOnAccent
                        font: ShellTokens.bodyStrong
                    }
                    TapHandler { onTapped: sheet.close() }
                }
            }
        }
    }

    function show() {
        visible = true
        requestActivate()
        card.forceActiveFocus()
    }
    function close() {
        visible = false
    }
    function toggle() {
        if (visible)
            close()
        else
            show()
    }
}
