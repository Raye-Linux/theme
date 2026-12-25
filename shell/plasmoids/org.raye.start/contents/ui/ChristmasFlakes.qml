// A few still snowflakes for an empty place of Start. It fills the room it
// is given and shows nothing when that is too small. Only pictures: no
// clicks, nothing for a screen reader, no animation.
import QtQuick
import org.raye.ui
import org.raye.shell

Item {
    id: flakes

    // where along the long side, where along the short one, size
    readonly property var places: [[0.02, 0.35, 13], [0.13, 0.78, 10], [0.25, 0.22, 16], [0.42, 0.70, 11],
                                   [0.58, 0.25, 12], [0.75, 0.74, 15], [0.88, 0.28, 10], [0.99, 0.65, 13]]
    // a short greeting in the middle, when it has room between the flakes
    property string words: ""
    readonly property bool upright: height > width

    visible: Math.max(width, height) >= 140 && Math.min(width, height) >= 32
    Accessible.ignored: true

    Text {
        id: greeting
        objectName: "christmasWords"
        anchors.centerIn: parent
        visible: flakes.words !== "" && implicitWidth + 72 <= flakes.width
        text: flakes.words
        font: Tokens.bodyStrong
        color: Tokens.accentText
        textFormat: Text.PlainText
        Accessible.ignored: true
    }
    Repeater {
        model: flakes.visible ? flakes.places : []
        Image {
            required property var modelData
            readonly property real across: flakes.upright ? modelData[1] : modelData[0]
            readonly property real down: flakes.upright ? modelData[0] : modelData[1]
            width: modelData[2]
            height: width
            x: Math.round((flakes.width - width) * across)
            y: Math.round((flakes.height - height) * down)
            visible: !greeting.visible || x + width + 8 < greeting.x || x > greeting.x + greeting.width + 8
            source: Tokens.night ? "christmasflake-night.svg" : "christmasflake-day.svg"
            sourceSize: Qt.size(width * 3, height * 3)
            mipmap: true
            opacity: Tokens.night ? 0.5 : 0.7
            Accessible.ignored: true
        }
    }
}
