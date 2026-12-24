// The clock on the taskbar: time over the short date, right aligned in
// Caption type with figures of even width, and the bell after them
// (BellBadge.qml). One hover target, as in Windows.
import QtQuick
import QtQuick.Templates as T
import org.raye.ui
import org.raye.shell

import "clocklogic.js" as Logic

T.AbstractButton {
    id: clock

    property date now: new Date()
    property bool twentyFour: true
    property bool showSeconds: false
    property bool showDate: true
    // "short", "weekday", "medium", "long" or "iso"
    property string dateStyle: "short"
    // the date and the time on one line
    property bool oneLine: false
    readonly property bool joined: oneLine && showDate && !vertical
    property int unreadCount: 0
    property bool doNotDisturb: false
    // 0 to 1 while a Focus session runs, -1 otherwise
    property real focusFraction: -1
    // off when the bell has a button of its own (the Windows 10 look) or
    // is not on the taskbar at all: the tooltip then says what is new
    property bool bellShown: true
    property bool selected: false
    property string longDate: ""
    // room around the button that still takes its clicks (see EdgeReach)
    property real reachLeft: 0
    property real reachTop: 0
    property real reachRight: 0
    property real reachBottom: 0
    // on a taskbar on a side of the screen: everything stacked and centred,
    // the time broken before AM or PM, the date without its year
    property bool vertical: ShellTokens.barVertical
    readonly property var timeLines: Logic.timeLines(now.getHours(), now.getMinutes(), now.getSeconds(), twentyFour, showSeconds)
    readonly property string shortDateText: now.toLocaleDateString(Qt.locale(), Logic.withoutYear(Qt.locale().dateFormat(Locale.ShortFormat)))
    // the widest a line may be across the bar
    // (read only on a side, where the button's width does not follow its text)
    readonly property real lineRoom: vertical ? Math.max(16, (width > 0 ? width : ShellTokens.buttonSize) - 8) : 0

    readonly property string timeText: Logic.timeText(now.getHours(), now.getMinutes(), now.getSeconds(), twentyFour, showSeconds)
    readonly property string dateText: {
        const format = Logic.dateFormat(dateStyle, Qt.locale().dateFormat(Locale.ShortFormat))
        return format !== "" ? now.toLocaleDateString(Qt.locale(), format)
                             : now.toLocaleDateString(Qt.locale(), dateStyle === "long" ? Locale.LongFormat : Locale.ShortFormat)
    }

    implicitWidth: vertical ? ShellTokens.buttonSize : row.implicitWidth + 2 * 8
    implicitHeight: vertical ? row.implicitHeight + 2 * 8 : ShellTokens.trayButtonSize
    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    containmentMask: EdgeReach {
        target: clock
        left: clock.reachLeft
        top: clock.reachTop
        right: clock.reachRight
        bottom: clock.reachBottom
    }
    Accessible.role: Accessible.Button
    Accessible.name: longDate + " " + timeText
    Accessible.description: unreadCount > 0 ? i18ndp("raye_shell_clock", "%1 new notification", "%1 new notifications", unreadCount)
                          : doNotDisturb ? i18nd("raye_shell_clock", "Do not disturb is on") : ""

    background: Rectangle {
        radius: ShellTokens.radiusButton
        color: clock.down ? ShellTokens.taskbarPressFill
             : clock.selected ? ShellTokens.taskbarSelectedFill
             : clock.hovered ? ShellTokens.taskbarHoverFill : "transparent"
        Behavior on color { ColorAnimation { duration: ShellTokens.durationFaster } }
        FocusRing { radius: ShellTokens.radiusButton; target: clock }
    }

    contentItem: Item {
        Grid {
            id: row
            anchors.centerIn: parent
            // one column on a side, else one row of what shows (a Grid adds
            // a spacing for a column it does not fill)
            columns: clock.vertical ? 1 : (clock.bellShown ? 2 : 1)
            verticalItemAlignment: Grid.AlignVCenter
            horizontalItemAlignment: Grid.AlignHCenter
            spacing: clock.vertical ? 4 : 8

            Column {
                // (each line is placed by its x: an anchor that comes and goes
                // with the bar's side leaves the column with a stale width)
                // room between the two lines, and it gives way before
                // the stack outgrows the button: see Logic.lineGap
                // (stacked on a side, the button grows with its lines instead)
                spacing: clock.vertical ? Logic.LINE_GAP : Logic.lineGap(timeLabel.implicitHeight,
                                       dateLabel.visible ? dateLabel.implicitHeight : 0,
                                       clock.height > 0 ? clock.height : clock.implicitHeight)
                Text {
                    id: timeLabel
                    objectName: "time"
                    x: (parent.width - width) / (clock.vertical ? 2 : 1)
                    text: clock.vertical ? clock.timeLines[0] : clock.joined ? clock.dateText + "  " + clock.timeText : clock.timeText
                    color: ShellTokens.taskbarText
                    font.family: "Inter"
                    font.pixelSize: 12
                    font.features: { "tnum": 1 }
                    lineHeightMode: Text.FixedHeight
                    lineHeight: 16
                    // never cut across a narrow bar: the type gives way first
                    width: clock.vertical ? Math.min(implicitWidth, clock.lineRoom) : implicitWidth
                    fontSizeMode: clock.vertical ? Text.HorizontalFit : Text.FixedSize
                    minimumPixelSize: 8
                    horizontalAlignment: Text.AlignHCenter
                }
                Text {
                    id: meridiemLabel
                    objectName: "meridiem"
                    anchors.horizontalCenter: parent.horizontalCenter
                    visible: clock.vertical && clock.timeLines.length > 1
                    text: clock.timeLines.length > 1 ? clock.timeLines[1] : ""
                    color: ShellTokens.taskbarText
                    font.family: "Inter"
                    font.pixelSize: 12
                }
                Text {
                    id: dateLabel
                    objectName: "date"
                    x: (parent.width - width) / (clock.vertical ? 2 : 1)
                    visible: clock.showDate && !clock.joined
                    text: clock.vertical ? clock.shortDateText : clock.dateText
                    color: ShellTokens.taskbarText
                    font.family: "Inter"
                    font.pixelSize: 12
                    lineHeightMode: Text.FixedHeight
                    lineHeight: 16
                    width: clock.vertical ? Math.min(implicitWidth, clock.lineRoom) : implicitWidth
                    fontSizeMode: clock.vertical ? Text.HorizontalFit : Text.FixedSize
                    minimumPixelSize: 8
                    horizontalAlignment: Text.AlignHCenter
                }
            }

            BellBadge {
                visible: clock.bellShown
                unreadCount: clock.unreadCount
                doNotDisturb: clock.doNotDisturb
                focusFraction: clock.focusFraction
            }
        }
    }

    RayeTooltip {
        visible: clock.hovered && !clock.down && !clock.selected && clock.longDate !== ""
        text: clock.bellShown || clock.unreadCount === 0 ? clock.longDate
            : clock.longDate + "\n" + i18ndp("raye_shell_clock", "%1 new notification", "%1 new notifications", clock.unreadCount)
    }
}
