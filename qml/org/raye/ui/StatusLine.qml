// The line at the bottom of a program's window, for the looks that have one
// (Tokens.statusHeight): short facts beside each other. Without it, nothing.
//
//   StatusLine { Layout.fillWidth: true; facts: ["Processes: 84", "CPU: 3%"] }
import QtQuick
import org.raye.ui

Rectangle {
    id: statusBar

    property var facts: []

    visible: Tokens.statusHeight > 0
    implicitHeight: visible ? Math.max(Tokens.statusHeight, metrics.height + Tokens.s3) : 0
    color: Tokens.statusFill
    clip: true
    Accessible.role: Accessible.StatusBar
    Accessible.name: facts.join(", ")

    FontMetrics { id: metrics; font: Tokens.caption }

    Rectangle { width: parent.width; height: 1; color: Tokens.statusLine }

    Row {
        anchors.fill: parent
        anchors.topMargin: 1
        Repeater {
            // the count, so a new figure changes a text and rebuilds nothing
            model: statusBar.visible ? statusBar.facts.length : 0
            delegate: Text {
                id: fact
                required property int index
                // never narrower than it has been: the next ones stay in place
                property real widest: 0
                onImplicitWidthChanged: widest = Math.max(widest, implicitWidth)
                width: widest
                height: parent.height
                leftPadding: Tokens.s4
                rightPadding: Tokens.s6
                verticalAlignment: Text.AlignVCenter
                text: statusBar.facts[index] ?? ""
                font: Tokens.caption
                color: Tokens.textPrimary
                Accessible.ignored: true
                Rectangle {
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    width: 1
                    height: parent.height - Tokens.s3
                    color: Tokens.statusLine
                }
            }
        }
    }
}
