// SPDX-License-Identifier: GPL-3.0-or-later
// org.raye.touchkeyboard: the keyboard button of the tray. It is there
// while the on-screen keyboard is on (Settings > Personalization > Text
// input) and opens or closes it with a click, touch screen or not.
import QtQuick
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.workspace.keyboardlayout as Keyboards

PlasmoidItem {
    id: root

    readonly property bool shown: Keyboards.KWinVirtualKeyboard.visible

    Plasmoid.status: Keyboards.KWinVirtualKeyboard.available ? PlasmaCore.Types.ActiveStatus : PlasmaCore.Types.HiddenStatus
    Plasmoid.hasConfigurationInterface: false
    Plasmoid.icon: "input-keyboard-virtual"
    Plasmoid.title: i18nd("raye_shell_touchkeyboard", "On-screen keyboard")
    toolTipMainText: Plasmoid.title
    toolTipSubText: shown ? i18nd("raye_shell_touchkeyboard", "Click to close it")
                          : i18nd("raye_shell_touchkeyboard", "Click to open it")
    preferredRepresentation: compactRepresentation

    function toggle() {
        if (shown) {
            Keyboards.KWinVirtualKeyboard.active = false
            return
        }
        // a keyboard turned off from elsewhere stays off for KWin
        Keyboards.KWinVirtualKeyboard.enabled = true
        Keyboards.KWinVirtualKeyboard.forceActivate()
    }

    // a click never takes the focus from the field being typed in
    fullRepresentation: Item {}
    onExpandedChanged: {
        if (expanded) {
            expanded = false
            toggle()
        }
    }
}
