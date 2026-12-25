// The background of a row in a program's list or menu: flat as Raye draws
// it, or the face of a look that has one (Tokens.listFace, listHoverFace).
//
//   RowFace { anchors.fill: parent; selected: row.selected; hovered: hover.hovered }
import QtQuick
import org.raye.ui

Rectangle {
    id: rowFace

    property bool selected: false
    property bool hovered: false
    property bool pressed: false
    // the row the arrow keys are on: a line around it
    property bool focused: false
    property var selectedFace: Tokens.listFace
    property var hoverFace: Tokens.listHoverFace
    readonly property var face: selected ? selectedFace : hovered || pressed ? hoverFace : null

    radius: Tokens.radiusControl
    color: face ? "transparent"
         : selected ? Tokens.fillSubtleSelected
         : pressed ? Tokens.fillSubtlePressed
         : hovered ? Tokens.fillSubtleHover : "transparent"
    border.width: focused ? 1 : 0
    border.color: Tokens.focusOuter
    Accessible.ignored: true

    Loader {
        active: rowFace.face !== null
        anchors.fill: parent
        anchors.margins: rowFace.border.width
        sourceComponent: GlossFace { face: rowFace.face; radius: rowFace.radius }
    }
}
