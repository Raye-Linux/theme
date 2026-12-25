// A window holding the panel on stand-ins for the game, the recorder and
// the sound; `calls` is what the panel asked for.
import QtQuick
import QtQuick.Window

import org.raye.ui
import "../qml"

Window {
    id: fixture

    property alias bar: fakeBar
    property alias sound: fakeSound
    property Item panel: item
    property list<string> calls
    // the look is one for the whole program: back to the default at the end
    property string look: ""
    onLookChanged: Tokens.forceLook = look
    Component.onDestruction: Tokens.forceLook = ""
    function call(what) { calls = Array.from(calls).concat([what]) }

    width: item.width
    height: item.height
    color: "#140f20"

    QtObject {
        id: fakeBar
        property int cpuTemp: 61
        property int gpuTemp: 70
        property string counter: "on"
        property bool recorderInstalled: true
        property bool recording: false
        signal closeRequested()
    }
    QtObject {
        id: fakeSound
        property bool volumeAvailable: true
        property int volume: 40
        property bool muted: false
        property bool micAvailable: true
        property int micVolume: 80
        property bool micMuted: false
        function setVolume(v) { volume = v; fixture.call("volume " + v) }
        function setMicVolume(v) { micVolume = v; fixture.call("mic " + v) }
        function toggleMute() { muted = !muted }
        function toggleMic() { micMuted = !micMuted }
    }
    GameBarPanel {
        id: item
        bar: fakeBar
        sound: fakeSound
        onClosed: (after) => fixture.call("closed " + after)
        onOpenSettings: fixture.call("settings")
    }
}
