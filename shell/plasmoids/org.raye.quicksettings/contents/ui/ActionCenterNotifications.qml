// The notifications of the Action Center, the Windows 10 look of quick
// settings (Win+A): the newest first, "Clear all", and a line when there
// is nothing. The toasts and the history stay the clock's; this is only
// the list. Raye's own drawing.
import QtQuick
import QtQuick.Controls as QQC2
import org.kde.notificationmanager as NotificationManager
import org.raye.ui
import org.raye.shell

import "quicklogic.js" as Logic

Item {
    id: area
    objectName: "actionCenterNotifications"

    signal openSettings(string page)

    // the backend's list: one made here would miss what came before
    property var notes: null

    AcrylicSurface { anchors.fill: parent }

    Text {
        id: heading
        x: 16
        y: 14
        text: i18nd("raye_shell_quicksettings", "Notifications")
        font: Tokens.bodyStrong
        color: Tokens.textPrimary
    }
    QQC2.AbstractButton {
        id: clearAll
        objectName: "clearAllNotifications"
        visible: !!area.notes && area.notes.count > 0
        anchors.right: parent.right
        anchors.rightMargin: 16
        anchors.verticalCenter: heading.verticalCenter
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
        id: list
        anchors { left: parent.left; right: parent.right; top: heading.bottom; bottom: manage.top
                  topMargin: 12; bottomMargin: 8; leftMargin: 8; rightMargin: 8 }
        clip: true
        spacing: 4
        model: area.notes
        delegate: Rectangle {
            required property var model
            width: ListView.view.width
            height: lines.implicitHeight + 16
            color: Tokens.fillSubtleHover
            radius: Tokens.radiusControl
            Column {
                id: lines
                x: 8
                y: 8
                width: parent.width - 16
                spacing: 2
                Text {
                    width: parent.width
                    text: model.applicationName || ""
                    textFormat: Text.PlainText
                    font: Tokens.caption
                    color: Tokens.textSecondary
                    elide: Text.ElideRight
                }
                Text {
                    width: parent.width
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
            }
        }
    }
    Text {
        objectName: "noNotifications"
        visible: !area.notes || area.notes.count === 0
        anchors.centerIn: list
        text: i18nd("raye_shell_quicksettings", "No new notifications")
        font: Tokens.body
        color: Tokens.textSecondary
    }
    QQC2.AbstractButton {
        id: manage
        anchors.left: parent.left
        anchors.leftMargin: 16
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 12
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
