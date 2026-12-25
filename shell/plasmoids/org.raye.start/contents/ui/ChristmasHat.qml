// The hat on the tip of the logo of the Start button. Only a picture: no
// clicks, nothing for a screen reader.
import QtQuick

Image {
    id: hat

    // the tip of the logo, in the parent
    property point tip: Qt.point(0, 0)

    width: 18
    height: width * 0.8
    // the middle of its brim sits just under the tip
    x: tip.x - width * 0.46
    y: tip.y + 2 - height * 0.77
    source: "christmashat.svg"
    sourceSize: Qt.size(width * 3, height * 3)
    mipmap: true
    Accessible.ignored: true
}
