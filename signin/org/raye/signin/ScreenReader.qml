// The screen reader (Orca) on the screens that ask for a password.
//
// Each screen starts it its own way: the lock screen asks the running
// desktop, the sign-in screen (signIn: true) has a reader of its own,
// raye-signin-reader.service.
//
// Out: available  there is a bus to ask
//      on         one runs, or was just asked for: nothing may show a
//                 password while this is true, a reader would read it out
//      keys       the shortcuts of the desktop, for these screens
// Do:  toggle()
//
// The bus comes from Plasma's module, made at run time: without it there
// is no row and no shortcut, and the screen works as before.
pragma Singleton

import QtQuick

QtObject {
    id: reader

    // a ReaderBus, a stand-in in the tests, or null
    property QtObject bus: null
    property bool signIn: false
    readonly property bool available: bus !== null
    readonly property bool running: bus !== null && bus.enabled === true
    // asked for, not seen yet
    property bool wanted: false
    readonly property bool on: running || wanted
    // how long a reader may take to start on a slow computer, in ms
    property int patience: 60000

    readonly property var keys: ["Ctrl+Meta+Return", "Ctrl+Meta+Enter", "Meta+Alt+S"]

    readonly property string unit: "raye-signin-reader.service"

    onRunningChanged: if (running) wanted = false

    function toggle() {
        if (!available || wanted)
            return
        wanted = !running
        if (signIn)
            askUnit(running ? "StopUnit" : "StartUnit")
        else
            askDesktop()
    }

    function askUnit(member) {
        bus.call({ service: "org.freedesktop.systemd1", path: "/org/freedesktop/systemd1",
                   iface: "org.freedesktop.systemd1.Manager", member: member,
                   text: [unit, "replace"] }, () => reader.wanted = false)
    }

    // Raye's own entry, or Plasma's accessibility service where it is missing
    function askDesktop() {
        askShortcut("org_raye_screen_reader_desktop", "_launch",
                    () => reader.askShortcut("kaccess", "Toggle Screen Reader On and Off",
                                             () => reader.wanted = false))
    }

    function askShortcut(component, action, failed) {
        bus.call({ service: "org.kde.kglobalaccel", path: "/component/" + component,
                   iface: "org.kde.kglobalaccel.Component", member: "invokeShortcut",
                   text: [action] }, failed)
    }

    property Timer _waiting: Timer {
        interval: reader.patience
        running: reader.wanted
        onTriggered: reader.wanted = false
    }

    Component.onCompleted: {
        var c = Qt.createComponent("ReaderBus.qml")
        if (c.status === Component.Ready)
            bus = c.createObject(reader)
    }
}
