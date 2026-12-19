import QtQuick
import QtQml.Models
import org.kde.plasma.private.volume

QtObject {
    id: audio

    property int revision: 0
    readonly property int normalVolume: PulseAudio.NormalVolume

    function streams() {
        const out = []
        for (let i = 0; i < instantiator.count; ++i)
            out.push(instantiator.objectAt(i))
        return out
    }

    property Instantiator instantiator: Instantiator {
        model: PulseObjectFilterModel {
            filters: [{ role: "VirtualStream", value: false }]
            sourceModel: SinkInputModel {}
        }

        delegate: QtObject {
            readonly property int pid: model.Client ? Number(model.Client.properties["application.process.id"] || 0) : 0
            readonly property string appName: model.Client ? String(model.Client.properties["application.name"] || "") : ""
            readonly property string portalAppId: model.Client ? String(model.Client.properties["pipewire.access.portal.app_id"] || "") : ""
            readonly property bool muted: model.Muted
            readonly property bool corked: model.Corked
            readonly property int volume: model.Volume

            function setVolume(value) { model.Volume = value }
            function setMuted(value) { model.Muted = value }

            onMutedChanged: audio.revision++
            onCorkedChanged: audio.revision++
            onVolumeChanged: audio.revision++
        }

        onObjectAdded: audio.revision++
        onObjectRemoved: audio.revision++
    }
}
