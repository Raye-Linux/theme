// Stand-in for the sound outputs: speakers in use, and headphones.
import QtQuick

ListModel {
    id: sinks
    component Sink: QtObject {
        property int index: 4
        property string name
        property int volume: 26214
        property bool muted: false
    }
    property QtObject speakers: Sink { name: "speakers" }
    property QtObject none: Sink { name: "auto_null" }
    property QtObject jack: Sink { name: "jack" }
    Component.onCompleted: {
        append({ Name: "speakers", Description: "Speakers", Default: true, PulseObject: speakers })
        append({ Name: "auto_null", Description: "Dummy Output", Default: false, PulseObject: none })
        append({ Name: "jack", Description: "Headphones", Default: false, PulseObject: jack })
    }
}
