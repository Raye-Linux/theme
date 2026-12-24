// SPDX-License-Identifier: GPL-3.0-or-later
// The Start button of the retro look: a teal key at the corner of the
// taskbar, round on the side of the apps, with the mark and its name.
// A person's accent colour takes the place of the teal when the bar does
// not swallow it.
import QtQuick
import org.raye.ui
import org.raye.shell

Item {
    id: key

    property string label: ""
    property bool hovered: false
    property bool pressed: false
    // the mark's own item sits in here, before the name
    readonly property int markWidth: 26
    // even, so the mark stays on whole pixels
    readonly property int preferredWidth: 2 * Math.ceil((10 + markWidth + 6 + name.implicitWidth + 22) / 2)

    // the middle of the key, or "transparent" for the teal
    readonly property color own: ownColour(Tokens.accent, ShellTokens.retroBar[1])
    readonly property bool teal: own.a === 0
    readonly property var stops: !teal ? [Qt.lighter(own, 1.7), Qt.lighter(own, 1.2), own, Qt.lighter(own, 1.15), Qt.darker(own, 1.5)]
                               : Tokens.night ? ["#4a8f95", "#17646b", "#0d4b53", "#145b63", "#07363d"]
                                              : ["#6fc0c4", "#1f8a90", "#10707a", "#1c848c", "#0a4f58"]
    readonly property color rim: !teal ? Qt.darker(own, 2) : Tokens.night ? "#052a30" : "#0a4248"

    // the accent, dark enough for white words, when its hue or its light
    // tells it from the bar
    function ownColour(accent, bar) {
        let colour = Qt.color(accent)
        while (Tokens.contrast("#ffffff", colour) < 4.5)
            colour = Qt.darker(colour, 1.08)
        const away = Math.abs(colour.hslHue - Qt.color(bar).hslHue)
        const hue = colour.hslSaturation > 0.3 && Math.min(away, 1 - away) > 1 / 12
        return hue || Tokens.contrast(colour, bar) >= 2 ? colour : Qt.color("transparent")
    }

    function shade(color) {
        return pressed ? Qt.darker(color, 1.25) : hovered ? Qt.lighter(color, 1.12) : color
    }

    Rectangle {
        objectName: "retroKey"
        anchors.fill: parent
        topRightRadius: Math.min(14, height / 2)
        bottomRightRadius: topRightRadius
        border.width: 1
        border.color: key.shade(key.rim)
        gradient: Gradient {
            GradientStop { position: 0.00; color: key.shade(key.stops[0]) }
            GradientStop { position: 0.12; color: key.shade(key.stops[1]) }
            GradientStop { position: 0.55; color: key.shade(key.stops[2]) }
            GradientStop { position: 0.88; color: key.shade(key.stops[3]) }
            GradientStop { position: 1.00; color: key.shade(key.stops[4]) }
        }
    }
    Text {
        id: name
        x: 10 + key.markWidth + 6
        anchors.verticalCenter: parent.verticalCenter
        text: key.label
        color: "#ffffff"
        style: Text.Raised
        styleColor: "#80101820"
        font.family: "Inter"
        font.pixelSize: 17
        font.weight: Font.DemiBold
        Accessible.ignored: true // the button says it
    }
}
