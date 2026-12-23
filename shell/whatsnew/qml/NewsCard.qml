// The card: what is new, at most three points. "Show me" turns it into a short
// tour that opens each thing in turn. It leaves by itself after a minute with
// nobody near it, and it is not shown again for the same version either way.
import QtQuick
import org.raye.ui
import org.raye.shell

Item {
    id: card

    required property QtObject backend

    // -1: the list; 0, 1, 2: the point being shown
    property int step: -1
    property string problem: ""
    property int leaveAfter: 60000
    readonly property var points: backend.points
    readonly property bool touring: step >= 0
    readonly property bool last: step === points.length - 1
    readonly property string heading: i18nd("raye_shell_whatsnew", "What is new in Raye %1", backend.version)
    readonly property bool inUse: hover.hovered || showButton.activeFocus || laterButton.activeFocus || neverButton.activeFocus

    signal done()

    function go(to) {
        problem = ""
        step = to
        backend.show(to)
    }

    width: 364
    height: column.implicitHeight + 32

    Accessible.role: Accessible.Notification
    Accessible.name: heading

    Keys.onEscapePressed: card.done()

    HoverHandler { id: hover }

    Timer {
        objectName: "leaveTimer"
        interval: card.leaveAfter
        running: !card.inUse && !card.touring
        onTriggered: card.done()
    }

    Connections {
        target: card.backend
        function onOpenFailed() {
            card.problem = i18nd("raye_shell_whatsnew", "This could not be opened. You can find it in Start.")
        }
    }

    // the shadow of the notifications, so the two look alike
    Repeater {
        model: 3
        Rectangle {
            required property int index
            anchors.fill: parent
            anchors.margins: -(index + 1) * 2
            anchors.topMargin: -(index + 1) * 2 + 2
            radius: ShellTokens.radiusFlyout + (index + 1) * 2
            color: Qt.rgba(0, 0, 0, Tokens.night ? 0.08 : 0.03)
        }
    }

    AcrylicSurface { anchors.fill: parent }

    Column {
        id: column
        x: 16
        y: 16
        width: parent.width - 32
        spacing: 12

        Text {
            objectName: "heading"
            width: parent.width
            text: card.touring ? i18ndc("raye_shell_whatsnew", "which point of the tour, of how many", "%1 of %2", card.step + 1, card.points.length)
                               : card.heading
            font: card.touring ? Tokens.caption : Tokens.bodyStrong
            color: card.touring ? Tokens.textSecondary : Tokens.textPrimary
            wrapMode: Text.WordWrap
            textFormat: Text.PlainText
        }

        Repeater {
            model: card.points
            Column {
                required property var modelData
                required property int index
                objectName: "point" + index
                width: column.width
                visible: !card.touring || index === card.step
                spacing: 2
                Text {
                    width: parent.width
                    text: modelData.title
                    font: card.touring ? Tokens.bodyStrong : Tokens.body
                    color: Tokens.textPrimary
                    wrapMode: Text.WordWrap
                    textFormat: Text.PlainText
                }
                Text {
                    width: parent.width
                    text: modelData.text
                    font: card.touring ? Tokens.body : Tokens.caption
                    color: Tokens.textSecondary
                    wrapMode: Text.WordWrap
                    textFormat: Text.PlainText
                }
            }
        }

        Text {
            objectName: "problem"
            width: parent.width
            visible: card.problem !== ""
            text: card.problem
            font: Tokens.body
            color: Tokens.statusCritical
            wrapMode: Text.WordWrap
            textFormat: Text.PlainText
            Accessible.role: Accessible.AlertMessage
        }

        // long words in some languages: the buttons go on a second line
        Flow {
            width: parent.width
            topPadding: 4
            spacing: 8

            AccentButton {
                id: showButton
                objectName: "showButton"
                text: !card.touring ? i18nd("raye_shell_whatsnew", "Show me")
                    : card.last ? i18nd("raye_shell_whatsnew", "Done") : i18nd("raye_shell_whatsnew", "Next")
                onClicked: card.touring && card.last ? card.done() : card.go(card.step + 1)
            }
            AccentButton {
                id: laterButton
                objectName: "laterButton"
                accent: false
                visible: !card.touring || !card.last
                text: card.touring ? i18nd("raye_shell_whatsnew", "Close") : i18nd("raye_shell_whatsnew", "Not now")
                onClicked: card.done()
            }
            AccentButton {
                id: neverButton
                objectName: "neverButton"
                accent: false
                visible: !card.touring
                text: i18nd("raye_shell_whatsnew", "Do not show again")
                onClicked: {
                    if (card.backend.never())
                        card.done()
                    else
                        card.problem = i18nd("raye_shell_whatsnew", "Your choice could not be saved. The disk may be full.")
                }
            }
        }
    }
}
