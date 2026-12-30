// Start's window with something of a given size in it.
import QtQuick

import "../contents/ui"

StartWindow {
    property alias content: item
    mainItem: Item {
        id: item
        width: 640
        height: 700
    }
}
