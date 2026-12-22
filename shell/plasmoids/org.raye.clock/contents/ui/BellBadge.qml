// The bell of the taskbar with its unread count, or its "z" when Do not
// disturb is on, and the ring of a Focus session around it. It sits in the
// clock's button, or in its own (NotificationsButton.qml).
import QtQuick
import org.raye.ui
import org.raye.shell

import "clocklogic.js" as Logic

Item {
    id: bell
    objectName: "bellBadge"

    property int unreadCount: 0
    property bool doNotDisturb: false
    // 0 to 1 while a Focus session runs, -1 otherwise
    property real focusFraction: -1
    readonly property string countText: Logic.countText(unreadCount)

    implicitWidth: 20
    implicitHeight: 20

    Canvas {
        id: ring
        objectName: "focusRing"
        anchors.fill: parent
        visible: bell.focusFraction >= 0
        property real fraction: Math.max(0, bell.focusFraction)
        onFractionChanged: requestPaint()
        onVisibleChanged: requestPaint()
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            ctx.lineWidth = 1.5
            ctx.strokeStyle = Qt.alpha(ShellTokens.taskbarText, 0.2)
            ctx.beginPath()
            ctx.arc(width / 2, height / 2, width / 2 - 1, 0, 2 * Math.PI)
            ctx.stroke()
            ctx.strokeStyle = ShellTokens.accent
            ctx.lineCap = "round"
            ctx.beginPath()
            ctx.arc(width / 2, height / 2, width / 2 - 1, -Math.PI / 2, -Math.PI / 2 + 2 * Math.PI * fraction)
            ctx.stroke()
        }
    }

    BellGlyph {
        objectName: "bell"
        anchors.centerIn: parent
        width: 16
        height: 16
        visible: bell.countText === ""
        color: ShellTokens.taskbarText
        sleeping: bell.doNotDisturb
        scale: bell.focusFraction >= 0 ? 0.8 : 1
    }

    Rectangle {
        objectName: "count"
        anchors.centerIn: parent
        visible: bell.countText !== ""
        width: Math.max(16, countLabel.implicitWidth + 6)
        height: 16
        radius: 8
        color: ShellTokens.accent
        Text {
            id: countLabel
            anchors.centerIn: parent
            text: bell.countText
            color: ShellTokens.textOnAccent
            font.family: "Inter"
            font.pixelSize: 10
            font.weight: Font.DemiBold
            font.features: { "tnum": 1 }
        }
    }
}
