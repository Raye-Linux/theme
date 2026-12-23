// The session bus for ScreenReader.qml, which loads this at run time.
//
// enabled is true while Orca holds its name on the bus, or while the
// desktop says that a reader is on.
import QtQuick
import org.kde.plasma.workspace.dbus as DBus

QtObject {
    id: root

    readonly property bool enabled: orca.registered
                                    || status.properties.ScreenReaderEnabled === true

    // message.text: the arguments, all of them text
    function call(message, failed) {
        var reply = DBus.SessionBus.asyncCall({
            service: message.service, path: message.path, iface: message.iface,
            member: message.member, arguments: message.text,
            signature: "(" + "s".repeat(message.text.length) + ")"
        })
        var done = () => { if (reply.isError) failed() }
        if (reply.isFinished)
            done()
        else
            reply.finished.connect(done)
    }

    property QtObject orca: DBus.DBusServiceWatcher {
        busType: DBus.BusType.Session
        watchedService: "org.gnome.Orca.Service"
    }

    property QtObject status: DBus.Properties {
        busType: DBus.BusType.Session
        service: "org.a11y.Bus"
        path: "/org/a11y/bus"
        iface: "org.a11y.Status"
    }
}
