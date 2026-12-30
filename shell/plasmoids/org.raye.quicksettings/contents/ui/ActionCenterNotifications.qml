// The notifications of the Action Center, the Windows 10 look of quick
// settings (Win+A): the link to their settings at the top, the newest
// first, "Clear all" over the tiles, and a line when there is nothing. The toasts and the history stay the clock's; this is only
// the list. Raye's own drawing.
import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import org.kde.notificationmanager as NotificationManager
import org.raye.ui
import org.raye.shell

import "quicklogic.js" as Logic

Item {
    id: area
    objectName: "actionCenterNotifications"

    signal openSettings(string page)
    // an app answered a click: the panel is in its way
    signal used()

    // a list role: a string list from Plasma (a list model, as in the
    // tests, can only keep it as lines of text)
    function list(value) {
        return typeof value === "string" ? value.split("\n").filter(t => t !== "") : Array.from(value || [])
    }

    // the backend's list: one made here would miss what came before
    property var notes: null

    QQC2.AbstractButton {
        id: clearAll
        objectName: "clearAllNotifications"
        visible: !!area.notes && area.notes.count > 0
        anchors.right: parent.right
        anchors.rightMargin: 16
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 4
        implicitWidth: clearText.implicitWidth
        implicitHeight: 24
        Accessible.name: clearText.text
        // Plasma clears the expired ones only; the rest is closed one by one
        onClicked: {
            area.notes.clear(NotificationManager.Notifications.ClearExpired)
            for (let row = area.notes.count - 1; row >= 0; --row)
                area.notes.close(area.notes.index(row, 0))
        }
        contentItem: Text {
            id: clearText
            text: i18nd("raye_shell_quicksettings", "Clear all")
            font: Tokens.body
            color: clearAll.hovered ? Tokens.textPrimary : Tokens.accentText
            verticalAlignment: Text.AlignVCenter
        }
    }

    ListView {
        id: noteList
        anchors { left: parent.left; right: parent.right; top: manage.bottom; bottom: clearAll.top
                  topMargin: 12; bottomMargin: 8; leftMargin: 8; rightMargin: 8 }
        clip: true
        spacing: 4
        model: area.notes
        delegate: Rectangle {
            id: note
            objectName: "actionCenterNote"
            required property int index
            required property var model
            readonly property bool clickable: !!model.hasDefaultAction
            readonly property var actionNames: area.list(model.actionNames)
            readonly property var actionLabels: area.list(model.actionLabels)
            readonly property int actionCount: Math.min(3, actionNames.length)
            width: ListView.view.width
            height: lines.implicitHeight + 16
            color: Tokens.fillSubtleHover
            radius: Tokens.radiusControl
            Accessible.role: Accessible.ListItem
            Accessible.name: [model.applicationName, model.summary].filter(t => !!t).join(", ")

            Rectangle {
                anchors.fill: parent
                radius: parent.radius
                visible: note.clickable && over.hovered
                color: Tokens.fillSubtleHover
            }
            HoverHandler { id: over }
            TapHandler {
                enabled: note.clickable
                onTapped: {
                    area.notes.invokeDefaultAction(area.notes.index(note.index, 0), NotificationManager.Notifications.Close)
                    area.used()
                }
            }
            QQC2.AbstractButton {
                id: closeNote
                objectName: "closeNotification"
                z: 1
                anchors { right: parent.right; top: parent.top; margins: 4 }
                width: 28
                height: 28
                hoverEnabled: true
                Accessible.name: i18nd("raye_shell_clock", "Clear")
                onClicked: area.notes.close(area.notes.index(note.index, 0))
                background: Rectangle {
                    radius: Tokens.radiusControl
                    color: closeNote.hovered ? Tokens.fillControlHover : "transparent"
                    FocusRing { target: closeNote }
                }
                contentItem: Item {
                    Kirigami.Icon {
                        anchors.centerIn: parent
                        width: 16
                        height: 16
                        source: "window-close-symbolic"
                        color: Tokens.textPrimary
                        isMask: true
                    }
                }
            }
            Column {
                id: lines
                x: 8
                y: 8
                width: parent.width - 16
                spacing: 2
                Text {
                    width: parent.width - closeNote.width
                    text: model.applicationName || ""
                    textFormat: Text.PlainText
                    font: Tokens.caption
                    color: Tokens.textSecondary
                    elide: Text.ElideRight
                }
                Text {
                    width: parent.width - closeNote.width
                    text: model.summary || ""
                    textFormat: Text.PlainText
                    font: Tokens.bodyStrong
                    color: Tokens.textPrimary
                    elide: Text.ElideRight
                }
                Text {
                    width: parent.width
                    visible: text !== ""
                    text: Logic.plain(model.body)
                    textFormat: Text.PlainText
                    font: Tokens.body
                    color: Tokens.textSecondary
                    wrapMode: Text.Wrap
                    maximumLineCount: 3
                    elide: Text.ElideRight
                }
                // the app's own buttons, side by side
                Row {
                    visible: note.actionCount > 0
                    width: parent.width
                    spacing: 4
                    topPadding: 6
                    Repeater {
                        model: note.actionCount
                        QQC2.AbstractButton {
                            id: action
                            objectName: "noteAction"
                            required property int index
                            width: (parent.width - (note.actionCount - 1) * 4) / note.actionCount
                            height: 32
                            hoverEnabled: true
                            Accessible.name: actionText.text
                            onClicked: area.notes.invokeAction(area.notes.index(note.index, 0), note.actionNames[index],
                                                               NotificationManager.Notifications.Close)
                            background: Rectangle {
                                radius: Tokens.radiusControl
                                color: action.down ? Tokens.fillControlPressed : action.hovered ? Tokens.fillControlHover : Tokens.fillControl
                                FocusRing { target: action }
                            }
                            contentItem: Text {
                                id: actionText
                                text: note.actionLabels[action.index] || ""
                                textFormat: Text.PlainText
                                font: Tokens.body
                                color: Tokens.textPrimary
                                elide: Text.ElideRight
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }
                    }
                }
            }
        }
    }
    Text {
        objectName: "noNotifications"
        visible: !area.notes || area.notes.count === 0
        anchors.centerIn: noteList
        text: i18nd("raye_shell_quicksettings", "No new notifications")
        font: Tokens.body
        color: Tokens.textSecondary
    }
    QQC2.AbstractButton {
        id: manage
        anchors.right: parent.right
        anchors.rightMargin: 16
        anchors.top: parent.top
        anchors.topMargin: 12
        implicitWidth: manageText.implicitWidth
        implicitHeight: 24
        Accessible.name: manageText.text
        onClicked: area.openSettings("system/notifications")
        contentItem: Text {
            id: manageText
            text: i18nd("raye_shell_quicksettings", "Manage notifications")
            font: Tokens.body
            color: manage.hovered ? Tokens.textPrimary : Tokens.accentText
            verticalAlignment: Text.AlignVCenter
        }
    }
}
