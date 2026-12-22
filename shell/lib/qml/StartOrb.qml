// SPDX-License-Identifier: GPL-3.0-or-later
// The round glass Start button of the Windows 7 look. Put the Raye logo in
// it: StartOrb { Kirigami.Icon { source: "raye-eye"; isMask: true; color: "white" } }
import QtQuick

Item {
    id: orb

    default property alias content: holder.data
    property color tint: "#2F6FCF"
    property bool hovered: false
    property bool pressed: false
    // Start is open.
    property bool open: false
    // No gloss: slow PCs and transparency turned off.
    property bool plain: false

    readonly property real lift: pressed ? -0.10 : hovered || open ? 0.16 : 0

    function shade(colour, amount, alpha) {
        const towards = amount >= 0 ? 1 : 0;
        const share = Math.abs(amount);
        return Qt.rgba(colour.r + (towards - colour.r) * share, colour.g + (towards - colour.g) * share,
                       colour.b + (towards - colour.b) * share, alpha === undefined ? 1 : alpha);
    }

    implicitWidth: 36
    implicitHeight: 36

    // The light around the button under the pointer and while Start is open.
    Rectangle {
        objectName: "startOrbHalo"
        anchors.centerIn: parent
        width: ball.width + 6
        height: width
        radius: width / 2
        color: orb.shade(orb.tint, 0.55, 0.45)
        visible: !orb.plain && (orb.hovered || orb.open)
    }

    Rectangle {
        id: ball
        objectName: "startOrbBall"
        anchors.centerIn: parent
        width: Math.min(orb.width, orb.height)
        height: width
        radius: width / 2
        border.width: 1
        border.color: orb.shade(orb.tint, -0.55, 0.9)
        color: orb.shade(orb.tint, orb.lift)
        gradient: orb.plain ? null : fill

        Gradient {
            id: fill
            GradientStop { position: 0.0; color: orb.shade(orb.tint, 0.38 + orb.lift) }
            GradientStop { position: 0.5; color: orb.shade(orb.tint, orb.lift) }
            GradientStop { position: 1.0; color: orb.shade(orb.tint, -0.30 + orb.lift) }
        }

        // The inner light edge.
        Rectangle {
            anchors.fill: parent
            anchors.margins: 1
            radius: width / 2
            color: "transparent"
            border.width: 1
            border.color: Qt.rgba(1, 1, 1, 0.45)
            visible: !orb.plain
        }

        // The gloss on the upper half.
        Rectangle {
            objectName: "startOrbGloss"
            anchors.horizontalCenter: parent.horizontalCenter
            y: parent.height * 0.07
            width: parent.width * 0.60
            height: parent.height * 0.44
            radius: height / 2
            visible: !orb.plain
            gradient: Gradient {
                GradientStop { position: 0.0; color: Qt.rgba(1, 1, 1, orb.pressed ? 0.35 : 0.62) }
                GradientStop { position: 1.0; color: Qt.rgba(1, 1, 1, 0.04) }
            }
        }
    }

    Item {
        id: holder
        anchors.fill: ball
        scale: orb.pressed ? 0.94 : 1
    }
}
