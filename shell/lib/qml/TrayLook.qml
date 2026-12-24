// How the look draws the arrow of the taskbar's hidden icons and the
// small popup they stand in. The notification area (Plasma's, with Raye's
// patch) asks for it: the icons, their order and their menus are its own.
import QtQuick
import QtQuick.Shapes
import QtQuick.Templates as T
import org.raye.ui
import org.raye.shell

Item {
    id: look

    visible: false

    // the square an icon stands in, and how many stand side by side
    readonly property int cellSize: ShellTokens.windows7 ? 32 : 40
    readonly property int columns: 3
    // between the popup and the taskbar
    readonly property int gap: ShellTokens.windows10 ? 0 : 8
    // the line of the Plasma theme over the open arrow: the other looks fill the arrow only
    readonly property bool themeLine: !ShellTokens.windows10 && !ShellTokens.classic

    readonly property Component surface: Rectangle {
        radius: Tokens.menuRadius
        color: Tokens.menuFill.a > 0 ? Tokens.menuFill : ShellTokens.acrylicSolid
        border.width: 1
        border.color: Tokens.menuBorder
    }

    readonly property Component highlight: Item {
        Rectangle {
            anchors.fill: parent
            anchors.margins: 2
            visible: Tokens.menuFace === null
            radius: Tokens.menuItemRadius
            color: ShellTokens.hoverFill
        }
        Loader {
            active: Tokens.menuFace !== null
            anchors.fill: parent
            anchors.margins: 2
            sourceComponent: GlossFace { face: Tokens.menuFace; radius: Tokens.menuItemRadius }
        }
    }

    // the Windows 7 look has a strip with a link under the icons
    readonly property Component footer: ShellTokens.windows7 ? strip : null
    Component {
        id: strip
        T.AbstractButton {
            id: link
            property QtObject entry: null
            implicitHeight: 34
            implicitWidth: label.implicitWidth + 24
            visible: entry !== null
            hoverEnabled: true
            text: entry ? entry.text : ""
            Accessible.role: Accessible.Link
            Accessible.name: text
            onClicked: entry.trigger()
            background: Rectangle {
                color: "transparent"
                Rectangle { width: parent.width; height: 1; color: Tokens.menuGutterLine }
                FocusRing { target: link }
            }
            contentItem: Text {
                id: label
                text: link.text
                font.family: ShellTokens.body.family
                font.pointSize: ShellTokens.body.pointSize
                font.underline: link.hovered
                color: Tokens.accentText
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                Accessible.ignored: true
            }
        }
    }

    readonly property Component arrow: Item {
        id: arrowItem

        property bool expanded: false
        property bool hovered: false
        property string edge: "bottom"
        // the way it points: away from the taskbar, back when the popup is open
        readonly property int turn: ({ bottom: 0, left: 90, top: 180, right: 270 })[edge] + (expanded ? 180 : 0)

        Rectangle {
            anchors.centerIn: parent
            width: 24
            height: Math.min(arrowItem.height, ShellTokens.buttonSize)
            radius: ShellTokens.radiusButton
            color: arrowItem.expanded ? ShellTokens.taskbarSelectedFill
                 : arrowItem.hovered ? ShellTokens.taskbarHoverFill : "transparent"
            border.width: ShellTokens.windows7 && (arrowItem.hovered || arrowItem.expanded) ? 1 : 0
            border.color: Qt.alpha(ShellTokens.taskbarText, 0.35)
        }
        Shape {
            anchors.centerIn: parent
            width: 10
            height: 10
            rotation: arrowItem.turn
            preferredRendererType: Shape.CurveRenderer
            Behavior on rotation { RotationAnimation { duration: ShellTokens.windows7 ? 0 : ShellTokens.durationFast; direction: RotationAnimation.Shortest } }
            ShapePath {
                strokeWidth: ShellTokens.windows7 ? 0 : 1.3
                strokeColor: ShellTokens.windows7 ? "transparent" : ShellTokens.taskbarText
                fillColor: ShellTokens.windows7 ? ShellTokens.taskbarText : "transparent"
                capStyle: ShapePath.RoundCap
                joinStyle: ShapePath.RoundJoin
                startX: 1; startY: 7
                PathLine { x: 5; y: 3 }
                PathLine { x: 9; y: 7 }
            }
        }
    }
}
