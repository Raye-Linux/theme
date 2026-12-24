// SPDX-License-Identifier: GPL-3.0-or-later
// The Start button of the retro look: a green key at the corner of the
// taskbar, round on the side of the apps, with the mark and its name.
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

    function shade(light, dark) {
        const color = Qt.color(Tokens.night ? dark : light)
        return pressed ? Qt.darker(color, 1.25) : hovered ? Qt.lighter(color, 1.12) : color
    }

    Rectangle {
        objectName: "retroKey"
        anchors.fill: parent
        topRightRadius: Math.min(14, height / 2)
        bottomRightRadius: topRightRadius
        border.width: 1
        border.color: key.shade("#1f5f22", "#12340f")
        gradient: Gradient {
            GradientStop { position: 0.00; color: key.shade("#86cc7d", "#5b9455") }
            GradientStop { position: 0.12; color: key.shade("#4fa64a", "#357a32") }
            GradientStop { position: 0.55; color: key.shade("#358c36", "#256425") }
            GradientStop { position: 0.88; color: key.shade("#3f9a3f", "#2c702c") }
            GradientStop { position: 1.00; color: key.shade("#256d2b", "#174a1c") }
        }
    }
    Text {
        id: name
        x: 10 + key.markWidth + 6
        anchors.verticalCenter: parent.verticalCenter
        text: key.label
        color: "#ffffff"
        style: Text.Raised
        styleColor: "#80103010"
        font.family: "Inter"
        font.pixelSize: 17
        font.weight: Font.DemiBold
        Accessible.ignored: true // the button says it
    }
}
