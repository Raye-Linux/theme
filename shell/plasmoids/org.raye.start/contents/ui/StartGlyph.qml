// SPDX-License-Identifier: GPL-3.0-or-later
// The pictures a person can put on the Start button instead of the Raye eye,
// all drawn here: a triangle, nine dots, a ring, a star.
import QtQuick
import QtQuick.Shapes

Item {
    id: glyph

    property string kind: "triangle"
    property color color: "white"

    readonly property real u: width / 24

    Grid {
        objectName: "dots"
        visible: glyph.kind === "dots"
        anchors.centerIn: parent
        columns: 3
        spacing: 3 * glyph.u
        Repeater {
            model: glyph.kind === "dots" ? 9 : 0
            Rectangle {
                width: 5 * glyph.u
                height: width
                radius: width / 2
                color: glyph.color
            }
        }
    }

    Rectangle {
        objectName: "ring"
        visible: glyph.kind === "ring"
        anchors.centerIn: parent
        width: 20 * glyph.u
        height: width
        radius: width / 2
        color: "transparent"
        border.width: 4 * glyph.u
        border.color: glyph.color
    }

    Shape {
        objectName: "shape"
        visible: glyph.kind === "triangle" || glyph.kind === "star"
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: glyph.color
            strokeWidth: 3 * glyph.u
            joinStyle: ShapePath.RoundJoin
            capStyle: ShapePath.RoundCap
            fillColor: glyph.kind === "star" ? glyph.color : "transparent"
            scale: Qt.size(glyph.u, glyph.u)
            PathSvg {
                path: glyph.kind === "star" ? "M12 3 L14.4 9.6 L21 12 L14.4 14.4 L12 21 L9.6 14.4 L3 12 L9.6 9.6 Z"
                                            : "M12 4 L21 20 L3 20 Z"
            }
        }
    }
}
