// What one applet of the shell tells the others while it runs. Nothing is
// kept: the applets share one QML engine, and with it this object.
pragma Singleton

import QtQuick

QtObject {
    // the notifications were shown (the Action Center opened): the bell's
    // count starts again from nothing
    signal notificationsSeen()

    // The Action Center of the Windows 10 look. Not every taskbar has one:
    // the copies on other screens and the bars on another edge keep the
    // bell in the clock.
    // the screens that have one, and the one it is open on ("": closed)
    property list<string> actionCenters
    property string actionCenterScreen: ""
    signal actionCenterRequested(string screen)

    function screenId(rect) { return rect.x + "," + rect.y }
    function moveActionCenter(from, to) {
        const others = Array.from(actionCenters).filter(s => s !== from && s !== to)
        actionCenters = to === "" ? others : others.concat([to])
    }
}
