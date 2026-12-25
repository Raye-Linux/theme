// The background of a column heading: flat with a short line at its end as
// Raye draws it, or the face of a look that has one (Tokens.columnFace).
//
//   background: ColumnFace { hovered: cell.hovered; pressed: cell.pressed }
import QtQuick
import org.raye.ui

Rectangle {
    id: columnFace

    property bool hovered: false
    property bool pressed: false
    // the last column of a list has no line after it
    property bool line: true
    readonly property var face: hovered || pressed ? Tokens.columnHoverFace : Tokens.columnFace

    color: face ? "transparent" : pressed ? Tokens.fillSubtlePressed : hovered ? Tokens.fillSubtleHover : "transparent"
    Accessible.ignored: true

    Loader {
        active: columnFace.face !== null
        anchors.fill: parent
        sourceComponent: GlossFace { face: columnFace.face; radius: 0 }
    }
    Rectangle {
        visible: columnFace.line
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.topMargin: columnFace.face ? 0 : Tokens.s3
        anchors.bottomMargin: anchors.topMargin
        width: 1
        color: Tokens.columnLine
    }
}
