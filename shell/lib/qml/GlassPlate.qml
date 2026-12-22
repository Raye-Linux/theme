// SPDX-License-Identifier: GPL-3.0-or-later
// The glossy plate of the Windows 7 look: taskbar buttons, the Start button
// and Start's power button sit on it. Pure QtQuick, colours come from outside.
import QtQuick

Item {
    id: plate

    property color tint: "#76A0D6"
    property bool dark: false
    property bool hovered: false
    property bool pressed: false
    // A window is open behind the button.
    property bool open: false
    // That window has the keyboard.
    property bool current: false
    // No gloss and no see-through: slow PCs and transparency turned off.
    property bool plain: false
    property real radius: 3
    // Where the pointer is, for the light that follows it; -1 means none.
    property real pointerX: -1

    readonly property real strength: pressed ? 0.62 : current ? 0.50 : hovered ? 0.42 : open ? 0.22 : 0
    readonly property color light: "#FFFFFF"
    readonly property color edge: dark ? Qt.rgba(1, 1, 1, 0.34) : Qt.rgba(1, 1, 1, 0.62)
    readonly property color rim: dark ? Qt.rgba(0, 0, 0, 0.55) : Qt.rgba(0.10, 0.17, 0.30, 0.50)

    function shade(colour, alpha) {
        return Qt.rgba(colour.r, colour.g, colour.b, alpha);
    }

    visible: strength > 0

    Rectangle {
        id: body
        objectName: "glassPlateBody"
        anchors.fill: parent
        radius: plate.radius
        border.width: 1
        border.color: plate.rim
        color: plate.plain ? plate.shade(plate.tint, Math.min(1, plate.strength + 0.18)) : "transparent"
        gradient: plate.plain ? null : fill

        Gradient {
            id: fill
            GradientStop { position: 0.0; color: plate.shade(plate.light, plate.strength * 0.70) }
            GradientStop { position: 0.48; color: plate.shade(plate.light, plate.strength * 0.34) }
            GradientStop { position: 0.52; color: plate.shade(plate.tint, plate.strength * 0.55) }
            GradientStop { position: 1.0; color: plate.shade(plate.tint, plate.strength * 0.95) }
        }
    }

    // The light under the pointer.
    Item {
        anchors.fill: parent
        anchors.margins: 1
        clip: true
        visible: !plate.plain && plate.hovered && plate.pointerX >= 0

        Rectangle {
            objectName: "glassPlateGlow"
            width: plate.height * 2.4
            height: parent.height
            x: plate.pointerX - width / 2
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: plate.shade(plate.light, 0.0) }
                GradientStop { position: 0.5; color: plate.shade(plate.light, 0.38) }
                GradientStop { position: 1.0; color: plate.shade(plate.light, 0.0) }
            }
        }
    }

    // The inner light edge.
    Rectangle {
        anchors.fill: parent
        anchors.margins: 1
        radius: Math.max(0, plate.radius - 1)
        color: "transparent"
        border.width: 1
        border.color: plate.edge
        visible: !plate.plain
        opacity: plate.pressed ? 0.45 : 1
    }
}
