// What the game bar shows: two temperatures, a line that says where the
// frame rate is, screenshot and recording, and two levels. `bar` knows the game
// and the recorder, `sound` the levels; the tests hand it stand-ins.
import QtQuick
import org.kde.kirigami as Kirigami
import org.raye.ui
import org.raye.shell

FocusScope {
    id: panel

    property QtObject bar
    property var sound
    property bool shown: true
    // what to do once the bar is off the screen: "", "screenshot", "record"
    property string after: ""

    readonly property int margin: 16
    readonly property int cardWidth: 400
    readonly property bool recording: !!bar && bar.recording

    // off the screen: the picture or the video can be taken without it
    signal closed(string after)
    signal openSettings()

    width: cardWidth + 2 * margin
    height: card.height + 2 * margin
    focus: true

    function leave(what) {
        if (!shown)
            return
        after = what || ""
        shown = false
    }
    function degrees(value) {
        return value >= 0 ? i18nd("raye_shell_gamebar", "%1 °C", value) : "–"
    }
    readonly property string counterText: {
        switch (bar ? bar.counter : "") {
        case "on": return i18nd("raye_shell_gamebar", "The game shows its frame rate in a corner. Some games cannot.")
        case "off": return i18nd("raye_shell_gamebar", "The frame counter is off. Turn on “Frame rate overlay” in Settings, then sign in again.")
        case "signin": return i18nd("raye_shell_gamebar", "The frame counter starts the next time you sign in.")
        }
        return ""
    }

    Keys.onEscapePressed: leave()
    Connections {
        target: panel.bar
        function onCloseRequested() { panel.leave() }
    }

    component Number: Item {
        id: number
        property string name
        property string value
        width: (panel.cardWidth - 32) / 2
        height: 52
        Accessible.role: Accessible.StaticText
        Accessible.name: name + ": " + (value === "–" ? i18nd("raye_shell_gamebar", "not known") : value)
        Text {
            text: number.value
            font.family: ShellTokens.body.family
            font.pixelSize: 24
            font.weight: Font.DemiBold
            font.features: { "tnum": 1 }
            color: value === "–" ? ShellTokens.textSecondary : ShellTokens.text
            Accessible.ignored: true
        }
        Text {
            anchors.bottom: parent.bottom
            width: parent.width - 8
            elide: Text.ElideRight
            text: number.name
            font: ShellTokens.caption
            color: ShellTokens.textSecondary
            Accessible.ignored: true
        }
    }

    // the soft shadow of the card
    Repeater {
        model: 4
        Rectangle {
            required property int index
            x: card.x - (index + 1) * 3
            y: card.y + slide.y - (index + 1) * 3 + 6
            width: card.width + 2 * (index + 1) * 3
            height: card.height + 2 * (index + 1) * 3 - 6
            radius: ShellTokens.radiusFlyout + (index + 1) * 3
            color: Qt.rgba(0, 0, 0, (Tokens.night ? 0.07 : 0.03) * slide.opacity)
        }
    }

    Item {
        id: slide
        width: panel.width
        height: panel.height
        opacity: panel.shown ? 1 : 0
        Behavior on opacity {
            SequentialAnimation {
                NumberAnimation { duration: ShellTokens.durationFast }
                ScriptAction { script: if (!panel.shown) panel.closed(panel.after) }
            }
        }

        Item {
            id: card
            x: panel.margin
            y: panel.margin
            width: panel.cardWidth
            height: column.height

            AcrylicSurface {
                anchors.fill: parent
                focused: panel.activeFocus
            }

            Column {
                id: column
                x: 16
                width: parent.width - 32
                topPadding: 8
                bottomPadding: 12
                spacing: 8

                Item {
                    width: parent.width
                    height: 32
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: i18nd("raye_shell_gamebar", "Game bar")
                        font: ShellTokens.bodyStrong
                        color: ShellTokens.text
                    }
                    Text {
                        anchors.right: closeButton.left
                        anchors.rightMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        text: i18nd("raye_shell_gamebar", "Esc to close")
                        font: ShellTokens.caption
                        color: ShellTokens.textSecondary
                    }
                    PanelButton {
                        id: closeButton
                        objectName: "close"
                        anchors.right: parent.right
                        anchors.rightMargin: -8
                        width: 32
                        height: 32
                        onTaskbar: false
                        toolTipText: i18nd("raye_shell_gamebar", "Close")
                        onClicked: panel.leave()
                        Kirigami.Icon {
                            anchors.centerIn: parent
                            width: 16
                            height: 16
                            source: "window-close-symbolic"
                            color: ShellTokens.text
                            isMask: true
                        }
                    }
                }

                Row {
                    Number {
                        objectName: "cpu"
                        name: i18nd("raye_shell_gamebar", "Processor")
                        value: panel.degrees(panel.bar ? panel.bar.cpuTemp : -1)
                    }
                    Number {
                        objectName: "gpu"
                        name: i18nd("raye_shell_gamebar", "Graphics card")
                        value: panel.degrees(panel.bar ? panel.bar.gpuTemp : -1)
                    }
                }

                Text {
                    objectName: "counterText"
                    width: parent.width
                    visible: text !== ""
                    wrapMode: Text.WordWrap
                    text: panel.counterText
                    font: ShellTokens.caption
                    color: ShellTokens.textSecondary
                }
                BarButton {
                    objectName: "settings"
                    visible: !!panel.bar && panel.bar.counter === "off"
                    width: parent.width
                    text: i18nd("raye_shell_gamebar", "Open Game Mode settings")
                    icon.name: "configure-symbolic"
                    onClicked: {
                        panel.openSettings()
                        panel.leave()
                    }
                }

                Row {
                    spacing: 8
                    BarButton {
                        objectName: "screenshot"
                        width: (column.width - 8) / 2
                        // another order would end the recording
                        enabled: !!panel.bar && panel.bar.recorderInstalled && !panel.recording
                        text: i18nd("raye_shell_gamebar", "Screenshot")
                        icon.name: "camera-photo-symbolic"
                        onClicked: panel.leave("screenshot")
                    }
                    BarButton {
                        objectName: "record"
                        width: (column.width - 8) / 2
                        enabled: !!panel.bar && panel.bar.recorderInstalled
                        on: panel.recording
                        text: panel.recording ? i18nd("raye_shell_gamebar", "Stop recording")
                                              : i18nd("raye_shell_gamebar", "Record")
                        icon.name: panel.recording ? "media-playback-stop-symbolic" : "media-record-symbolic"
                        onClicked: panel.leave("record")
                    }
                }
                Text {
                    objectName: "recordText"
                    width: parent.width
                    wrapMode: Text.WordWrap
                    text: panel.recording ? i18nd("raye_shell_gamebar", "Recording. Screenshots come back when you stop.")
                                          : i18nd("raye_shell_gamebar", "After Record, click the screen to start. No sound for now.")
                    font: ShellTokens.caption
                    color: ShellTokens.textSecondary
                }

                Rectangle {
                    width: parent.width
                    height: 1
                    color: ShellTokens.separator
                }

                LevelRow {
                    objectName: "volume"
                    width: parent.width
                    visible: !!panel.sound && panel.sound.volumeAvailable
                    label: i18nd("raye_shell_gamebar", "Sound")
                    muteText: muted ? i18nd("raye_shell_gamebar", "Turn the sound on") : i18nd("raye_shell_gamebar", "Mute the sound")
                    muted: !!panel.sound && panel.sound.muted
                    value: panel.sound ? panel.sound.volume : 0
                    iconName: muted ? "audio-volume-muted-symbolic" : "audio-volume-high-symbolic"
                    onMoved: (v) => panel.sound.setVolume(v)
                    onMuteClicked: panel.sound.toggleMute()
                }
                LevelRow {
                    objectName: "microphone"
                    width: parent.width
                    visible: !!panel.sound && panel.sound.micAvailable
                    label: i18nd("raye_shell_gamebar", "Microphone")
                    muteText: muted ? i18nd("raye_shell_gamebar", "Turn the microphone on") : i18nd("raye_shell_gamebar", "Mute the microphone")
                    muted: !!panel.sound && panel.sound.micMuted
                    value: panel.sound ? panel.sound.micVolume : 0
                    iconName: muted ? "microphone-sensitivity-muted-symbolic" : "audio-input-microphone-symbolic"
                    onMoved: (v) => panel.sound.setMicVolume(v)
                    onMuteClicked: panel.sound.toggleMic()
                }
            }
        }
    }
}
