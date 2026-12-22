// Stand-in for the sound outputs: speakers in use, and headphones.
import QtQuick

ListModel {
    id: sinks
    property QtObject speakers: QtObject {
        property int index: 4
        property string name: "speakers"
        property int volume: 26214
        property bool muted: false
    }
    Component.onCompleted: {
        append({ Name: "auto_null", Description: "Dummy Output", Default: false, PulseObject: null })
        append({ Name: "jack", Description: "Headphones", Default: false, PulseObject: null })
        insert(0, { Name: "speakers", Description: "Speakers", Default: true, PulseObject: sinks.speakers })
    }
}
