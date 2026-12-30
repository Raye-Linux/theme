// The window Start stands in. It is always as large as what it holds: with
// the smallest and the largest size equal, the window manager does not let
// Win + drag pull it to another size or, from its left or top edge, to
// another place.
import QtQuick
import org.kde.plasma.core as PlasmaCore

PlasmaCore.Dialog {
    id: window

    property bool holding: false
    // Every change of a limit pushes the window into the limits there are
    // at that moment, in both directions: first all of them make room, the
    // window takes its size again, and only then they close around it.
    function holdSize() {
        if (holding)
            return
        holding = true
        const w = width
        const h = height
        minimumWidth = Math.min(minimumWidth, w)
        minimumHeight = Math.min(minimumHeight, h)
        maximumWidth = Math.max(maximumWidth, w)
        maximumHeight = Math.max(maximumHeight, h)
        width = w
        height = h
        minimumWidth = w
        minimumHeight = h
        maximumWidth = w
        maximumHeight = h
        holding = false
    }

    location: PlasmaCore.Types.Floating
    type: PlasmaCore.Dialog.AppletPopup
    // the panel draws its own acrylic and shadow, so they slide with it
    backgroundHints: PlasmaCore.Dialog.NoBackground
    hideOnWindowDeactivate: true
    visible: false
    onWidthChanged: holdSize()
    onHeightChanged: holdSize()
    Component.onCompleted: holdSize()
}
