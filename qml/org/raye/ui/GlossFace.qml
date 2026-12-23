// The glossy key of a look that has one (Tokens.face*, Tokens.menuFace):
// a light upper half, a deeper lower half, a border and a light line
// inside it. Load it only while the look has faces:
//
//   Loader { active: Tokens.glossy; anchors.fill: parent
//            sourceComponent: GlossFace { face: Tokens.face(false, true, hovered, down) } }
import QtQuick
import org.raye.ui

Rectangle {
    id: key

    property var face: null
    readonly property var _stops: face ? face.stops : ["transparent", "transparent", "transparent", "transparent"]

    visible: face !== null
    radius: Tokens.radiusControl
    border.width: 1
    border.color: face ? face.border : "transparent"
    gradient: Gradient {
        GradientStop { position: 0.00; color: key._stops[0] }
        GradientStop { position: 0.49; color: key._stops[1] }
        GradientStop { position: 0.50; color: key._stops[2] }
        GradientStop { position: 1.00; color: key._stops[3] }
    }
    Rectangle {
        anchors.fill: parent
        anchors.margins: 1
        radius: Math.max(0, key.radius - 1)
        color: "transparent"
        border.width: 1
        border.color: key.face ? key.face.light : "transparent"
    }
}
