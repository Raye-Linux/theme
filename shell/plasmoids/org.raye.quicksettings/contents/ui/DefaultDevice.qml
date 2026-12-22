import QtQml
import QtQml.Models

// The default device of a list of sound devices. Plasma's PreferredDevice only
// hears of changes: on a slow start it is made after the devices came in, and
// then it stays empty for the whole session.
Instantiator {
    id: list

    property var device: null

    function read() {
        let found = null
        for (let i = 0; i < count; ++i) {
            const o = objectAt(i)
            if (o && o.pulseObject && (o.isDefault || !found))
                found = o.pulseObject
            if (o && o.isDefault)
                break
        }
        device = found
    }

    delegate: QtObject {
        required property var model
        readonly property bool isDefault: !!model.Default
        readonly property var pulseObject: model.PulseObject
        onIsDefaultChanged: list.read()
        onPulseObjectChanged: list.read()
    }
    onObjectAdded: read()
    onObjectRemoved: read()
}
