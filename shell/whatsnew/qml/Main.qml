// The window around the card: see-through, with room for the shadow.
import QtQuick
import QtQuick.Window

Window {
    id: window

    required property QtObject backend

    // the card is 12 px from the edge of the screen and from the taskbar
    readonly property int room: 12

    width: card.width + 2 * room
    height: card.height + 2 * room
    color: "transparent"
    flags: Qt.FramelessWindowHint
    title: card.heading

    NewsCard {
        id: card
        x: window.room
        y: window.room
        backend: window.backend
        onDone: Qt.quit()
    }
}
