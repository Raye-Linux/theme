// The sound and microphone the panel's two sliders move: the ones the PC
// uses now.
import QtQuick
import org.kde.plasma.private.volume
import org.raye.shell

Item {
    id: sound

    readonly property var sink: PreferredDevice.sink || knownSinks.device
    readonly property var source: PreferredDevice.source || knownSources.device
    DefaultDevice { id: knownSinks; model: SinkModel {} }
    DefaultDevice { id: knownSources; model: SourceModel {} }

    function percent(device) {
        return device ? Math.round(device.volume / PulseAudio.NormalVolume * 100) : 0
    }
    function set(device, value) {
        if (!device)
            return
        device.volume = Math.round(value / 100 * PulseAudio.NormalVolume)
        if (value > 0 && device.muted)
            device.muted = false
    }

    // what the sound server gives when there is no output at all
    readonly property bool volumeAvailable: !!sink && sink.name !== "auto_null"
    readonly property int volume: percent(sink)
    readonly property bool muted: !!sink && sink.muted
    function setVolume(value) { set(sink, value) }
    function toggleMute() { if (sink) sink.muted = !sink.muted }

    readonly property bool micAvailable: !!source
    readonly property int micVolume: percent(source)
    readonly property bool micMuted: !!source && source.muted
    function setMicVolume(value) { set(source, value) }
    function toggleMic() { if (source) source.muted = !source.muted }
}
