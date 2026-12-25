// One button of the taskbar: the app's icon (and its window title when
// apps are not combined) on a 40 x 40 backplate with 4 px corners, the
// pill under the icon (short and grey when the app runs, long and accent
// for the window in use), the badge at the top right, the amber
// backplate of an app asking for attention, the hop of an app starting.
// In the Windows 10 look the button is a square as tall as the taskbar,
// and a running app gets a line along its bottom edge instead of the pill;
// a second edge on the right says that it has several windows. In the
// Windows 7 look a running app sits on a glass plate, brighter for the
// window in use, with the edges of up to two more behind it.
import QtQuick
import org.kde.kirigami as Kirigami
import org.raye.ui
import org.raye.shell

import "taskbarlogic.js" as Logic

Item {
    id: button

    // the row of the tasks model and its roles
    property int index: -1
    property string title: ""
    property var iconSource: ""
    property bool isLauncher: false
    property bool isStartup: false
    property bool isActive: false
    property bool isMinimized: false
    property bool demandsAttention: false
    property int childCount: 0

    property bool small: false
    property bool windows10: false
    property bool windows7: false
    // a blue key for each open window
    property bool retro: false
    // a bar painted in the accent (Blocks), and its colour
    property bool accentBar: Tokens.barTint > 0
    readonly property color barColor: ShellTokens.taskbarSolid
    readonly property real plateRadius: windows10 ? 0 : ShellTokens.radiusButton
    property bool labelShown: false
    property int count: 0                 // the badge, 0 for none
    property bool flashing: true
    // the keyboard is on this button (Meta+T, then the arrows)
    property bool keyboardCurrent: false
    // room around the button that still takes its clicks: down to the
    // screen's edge and half way to the next button
    property real reachX: 0
    property real reachY: 0
    // the screen edge the taskbar is on: the pill sits on that side of the
    // button, and a drag moves the button along the bar (down a side)
    property string edge: "bottom"
    readonly property bool vertical: edge === "left" || edge === "right"

    readonly property string indicator: Logic.indicator({ isLauncher: isLauncher, isStartup: isStartup,
                                                          isActive: isActive, isMinimized: isMinimized })
    readonly property string badge: Logic.badgeText(count)
    readonly property bool attention: demandsAttention && flashing && !isActive
    // the button's size along the bar
    readonly property real alongSize: vertical ? height : width
    readonly property int iconSize: small ? ShellTokens.iconSmallSize : windows7 ? ShellTokens.taskIconSize : ShellTokens.iconSize
    readonly property bool hovered: mouse.containsMouse
    readonly property bool pressed: mouse.pressed && !dragging
    property bool dragging: false

    signal clicked(string button, bool shift, bool ctrl)
    signal contextMenuRequested()
    // a file held over the button for 500 ms
    signal dragHeld()
    signal filesDropped(var urls)
    // the button was dragged sideways by dx px and let go; px is where the
    // pointer is in the row. Both are taken in the row, not in the button,
    // which moves under the pointer.
    signal moveRequested(real dx)
    signal moving(real dx, real px)

    implicitWidth: small ? ShellTokens.buttonSmallSize : ShellTokens.buttonSize
    implicitHeight: small ? ShellTokens.buttonSmallSize : ShellTokens.buttonSize

    Accessible.role: Accessible.Button
    Accessible.name: title
    Accessible.description: badge !== "" ? i18ndp("raye_shell_taskbar", "%1 new item", "%1 new items", count) : ""
    Accessible.onPressAction: button.clicked("left", false, false)

    // the icon jumps 6 px up and back when the app starts
    function hop() {
        hopAnimation.restart()
    }

    onIsStartupChanged: if (isStartup) hop()

    // --- backplate ---------------------------------------------------------
    Rectangle {
        id: plate
        objectName: "backplate"
        anchors.fill: parent
        radius: button.plateRadius
        color: button.windows7 || retroPlate.active ? "transparent"
             : button.pressed ? ShellTokens.taskbarPressFill
             : button.isActive && !button.isMinimized ? ShellTokens.taskbarSelectedFill
             : button.hovered ? ShellTokens.taskbarHoverFill : "transparent"
        Behavior on color { ColorAnimation { duration: ShellTokens.durationFaster } }
    }

    // only made in the Windows 7 look
    Loader {
        id: glass
        objectName: "glass"
        anchors.fill: parent
        active: button.windows7
        sourceComponent: Item {
            // the windows behind the one in front: up to two edges
            readonly property int behind: button.labelShown ? 0 : Math.max(0, Math.min(button.childCount, 3) - 1)

            GlassPlate {
                id: front
                objectName: "glassPlate"
                anchors { fill: parent; rightMargin: parent.behind * 3 }
                tint: ShellTokens.glassTint
                dark: ShellTokens.taskbarDark
                radius: button.plateRadius
                hovered: button.hovered
                pressed: button.pressed
                open: button.indicator !== "none" && button.indicator !== "starting"
                current: button.isActive && !button.isMinimized
                pointerX: button.hovered ? mouse.mouseX - button.reachX : -1
            }

            Repeater {
                model: parent.behind
                Item {
                    required property int index
                    objectName: "glassEdge"
                    x: front.width + index * 3
                    y: 1 + index
                    width: 3
                    height: parent.height - 2 * y
                    Rectangle { anchors.fill: parent; color: Qt.alpha(front.light, 0.22) }
                    Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: front.rim }
                }
            }
        }
    }

    // only made in the retro look, for an app with a window
    Loader {
        id: retroPlate
        objectName: "retroPlate"
        anchors.fill: parent
        active: button.retro && button.indicator !== "none"
        sourceComponent: Rectangle {
            readonly property bool sunken: button.pressed || (button.isActive && !button.isMinimized)
            readonly property color base: ShellTokens.retroKey[sunken ? 2 : button.hovered ? 1 : 0]
            radius: button.plateRadius
            border.width: 1
            border.color: Qt.darker(base, 1.4)
            gradient: Gradient {
                GradientStop { position: 0.0; color: sunken ? Qt.darker(base, 1.2) : Qt.lighter(base, 1.3) }
                GradientStop { position: 0.2; color: base }
                GradientStop { position: 1.0; color: sunken ? Qt.lighter(base, 1.15) : Qt.darker(base, 1.08) }
            }
        }
    }

    // amber when the app asks for attention: three pulses, then steady
    Rectangle {
        id: attentionPlate
        objectName: "attention"
        anchors.fill: parent
        radius: button.plateRadius
        color: Qt.alpha(ShellTokens.attention, 0.8)
        visible: button.attention
        opacity: 1
        onVisibleChanged: if (visible) pulse.restart(); else pulse.stop()

        SequentialAnimation {
            id: pulse
            loops: 3
            NumberAnimation { target: attentionPlate; property: "opacity"; to: 0.3; duration: ShellTokens.durationSlow; easing.type: Easing.InOutQuad }
            NumberAnimation { target: attentionPlate; property: "opacity"; to: 1; duration: ShellTokens.durationSlow; easing.type: Easing.InOutQuad }
        }
    }

    FocusRing {
        radius: button.plateRadius
        shown: button.keyboardCurrent
        says: button.title
    }

    // --- icon and title ----------------------------------------------------
    Item {
        id: content
        anchors.fill: parent
        scale: button.pressed ? ShellTokens.pressScale : 1
        Behavior on scale { NumberAnimation { duration: ShellTokens.durationFaster; easing: Motion.pointToPoint } }

        // only made on the blue bar of the retro look and on a bar in the
        // accent, under an icon that colour would swallow
        Loader {
            id: lightPlate
            objectName: "lightPlate"
            active: (button.retro || button.accentBar) && IconContrast.revision >= 0
                    && IconContrast.lost(button.iconSource, button.retro ? ShellTokens.retroBar[1] : button.barColor,
                                         button.retro ? ShellTokens.retroBar[2] : button.barColor)
            anchors.centerIn: icon
            width: button.iconSize + 2
            height: width
            sourceComponent: Rectangle {
                radius: button.retro ? 5 : button.plateRadius
                color: Tokens.night ? "#dfe6f6" : "#f6f8fd"
            }
        }

        Kirigami.Icon {
            id: icon
            objectName: "icon"
            // on its plate, as large as the signs of the other icons
            readonly property int inset: lightPlate.active ? 2 : 0
            width: button.iconSize - 2 * inset
            height: width
            x: button.labelShown ? 8 + inset : Math.round((parent.width - width) / 2)
            y: Math.round((parent.height - height) / 2) + hopOffset
            property real hopOffset: 0
            source: button.iconSource
            // the light on the glass plate says it already
            active: button.hovered && !button.windows7
            opacity: button.isStartup ? 0.75 : 1
            Behavior on opacity { NumberAnimation { duration: ShellTokens.durationFast } }

            SequentialAnimation {
                id: hopAnimation
                NumberAnimation { target: icon; property: "hopOffset"; to: -ShellTokens.launchHop; duration: ShellTokens.durationSlow / 2; easing: Motion.entrance }
                NumberAnimation { target: icon; property: "hopOffset"; to: 0; duration: ShellTokens.durationSlow / 2; easing.type: Easing.OutBounce }
            }
        }

        Text {
            objectName: "label"
            visible: button.labelShown
            anchors { left: icon.right; leftMargin: 8 + icon.inset; right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
            text: button.title
            elide: Text.ElideRight
            color: ShellTokens.taskbarText
            font: ShellTokens.caption
            textFormat: Text.PlainText
        }

        // the badge: a 16 px accent circle (wider for 99+) on the icon's corner
        Rectangle {
            objectName: "badge"
            visible: button.badge !== ""
            height: ShellTokens.badgeSize
            width: Math.max(height, badgeText.implicitWidth + 8)
            radius: height / 2
            color: ShellTokens.badge
            border.width: 1
            border.color: ShellTokens.taskbarSolid
            x: icon.x + icon.width - width / 2 - 2
            y: icon.y - height / 2 + 2

            Text {
                id: badgeText
                anchors.centerIn: parent
                text: button.badge
                color: ShellTokens.textOnAccent
                font.family: "Inter"
                font.pixelSize: 10
                font.weight: Font.DemiBold
                font.features: { "tnum": 1 }
            }
        }
    }

    // --- the pill under the icon -------------------------------------------
    Item {
        id: pillHolder
        readonly property int margin: button.windows10 ? 0 : button.small ? 1 : 2
        x: button.edge === "left" ? margin : button.edge === "right" ? parent.width - width - margin
                                                                    : Math.round((parent.width - width) / 2)
        y: button.edge === "top" ? margin : button.edge === "bottom" ? parent.height - height - margin
                                                                    : Math.round((parent.height - height) / 2)
        width: pill.width
        height: pill.height

        Rectangle {
            id: pill
            objectName: "pill"
            anchors.centerIn: parent
            // along the button's edge, and across it
            property real pillLength: button.windows10 ? (button.indicator === "focused" ? button.alongSize : button.alongSize - 12)
                                    : button.indicator === "focused" ? ShellTokens.pillLong : ShellTokens.pillShort
            readonly property real pillThickness: button.windows10 ? 2 : ShellTokens.pillHeight
            width: button.vertical ? pillThickness : pillLength
            height: button.vertical ? pillLength : pillThickness
            radius: button.windows10 ? 0 : pillThickness / 2
            color: button.indicator === "focused" || button.windows10 ? ShellTokens.taskbarAccent : ShellTokens.pillRunningOnTaskbar
            opacity: button.indicator === "none" || button.windows7 || button.retro ? 0 : 1

            // loading: the short pill breathes until the window shows (runs
            // only while the app starts)
            SequentialAnimation on pillLength {
                running: button.indicator === "starting" && !button.windows10 && !button.windows7 && ShellTokens.durationSlow > 0
                loops: Animation.Infinite
                alwaysRunToEnd: true
                NumberAnimation { to: ShellTokens.pillShort + 6; duration: ShellTokens.durationSlow; easing.type: Easing.InOutQuad }
                NumberAnimation { to: ShellTokens.pillShort; duration: ShellTokens.durationSlow; easing.type: Easing.InOutQuad }
            }
            Behavior on pillLength { NumberAnimation { duration: ShellTokens.durationFast; easing: Motion.pointToPoint } }
            Behavior on color { ColorAnimation { duration: ShellTokens.durationFast } }
            Behavior on opacity { NumberAnimation { duration: ShellTokens.durationFast } }
        }
    }

    // several windows of one app in the Windows 10 look: a second edge on
    // the right, as if another button lay behind this one
    Item {
        objectName: "groupEdge"
        anchors { right: parent.right; top: parent.top; bottom: parent.bottom }
        width: 4
        visible: button.windows10 && button.childCount > 1
        Rectangle {
            width: 1
            height: parent.height
            color: ShellTokens.taskbarSolid
        }
        Rectangle {
            x: 1
            width: 3
            height: parent.height
            color: ShellTokens.taskbarHoverFill
        }
    }

    // --- input -------------------------------------------------------------
    MouseArea {
        id: mouse
        anchors.fill: parent
        anchors.leftMargin: -button.reachX
        anchors.rightMargin: -button.reachX
        anchors.topMargin: -button.reachY
        anchors.bottomMargin: -button.reachY
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.MiddleButton | Qt.RightButton
        // the plain arrow, also while a button is dragged to a new place
        // (the drag is this area's own, never a drag and drop)
        cursorShape: Qt.ArrowCursor
        // in the row: the button follows the pointer, so a position in the
        // button would take its own move away from the next one
        property real pressX: 0
        function rowX(event) {
            if (button.vertical)
                return button.parent ? mapToItem(button.parent, 0, event.y).y : event.y
            return button.parent ? mapToItem(button.parent, event.x, 0).x : event.x
        }

        // the release that ends a drag is not also a click
        property bool dropped: false

        onPressed: event => {
            pressX = rowX(event)
            dropped = false
            button.dragging = false
        }
        onPositionChanged: event => {
            if (!pressed || !(pressedButtons & Qt.LeftButton))
                return
            const px = rowX(event)
            if (!button.dragging && Math.abs(px - pressX) > Qt.styleHints.startDragDistance)
                button.dragging = true
            if (button.dragging)
                button.moving(px - pressX, px)
        }
        onReleased: event => {
            if (button.dragging) {
                // asked first: the row settles the new order before the
                // button stops following the pointer
                button.moveRequested(rowX(event) - pressX)
                dropped = true
                button.dragging = false
            }
        }
        onCanceled: button.dragging = false
        onClicked: event => {
            if (button.dragging || dropped)
                return
            if (event.button === Qt.RightButton) {
                button.contextMenuRequested()
                return
            }
            if (event.button === Qt.LeftButton && button.isLauncher)
                button.hop()
            button.clicked(event.button === Qt.MiddleButton ? "middle" : "left",
                           (event.modifiers & Qt.ShiftModifier) !== 0,
                           (event.modifiers & Qt.ControlModifier) !== 0)
        }
    }

    // a file dragged over the button brings its window up after 500 ms
    DropArea {
        anchors.fill: mouse
        keys: ["text/uri-list"]
        onEntered: holdTimer.restart()
        onExited: holdTimer.stop()
        onDropped: drop => {
            holdTimer.stop()
            if (drop.hasUrls)
                button.filesDropped(drop.urls)
        }

        Timer {
            id: holdTimer
            interval: 500
            onTriggered: button.dragHeld()
        }
    }
}
