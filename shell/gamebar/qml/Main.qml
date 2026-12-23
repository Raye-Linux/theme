// The game bar's window. An open game keeps the keyboard (see main.cpp).
import QtQuick
import QtQuick.Window
import org.raye.shell

Window {
    id: root

    required property QtObject bar

    width: panelItem.width
    height: panelItem.height
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
    color: "transparent"
    title: i18nd("raye_shell_gamebar", "Game bar")

    Sound { id: levels }
    // the screen without the bar has to be drawn before it is taken
    Timer {
        id: gone
        interval: 150
        onTriggered: {
            if (panelItem.after === "screenshot")
                root.bar.screenshot()
            else if (panelItem.after === "record")
                root.bar.toggleRecording()
            root.bar.quit()
        }
    }
    GameBarPanel {
        id: panelItem
        bar: root.bar
        sound: levels
        onOpenSettings: Launcher.openSettings("gaming/game-mode")
        onClosed: {
            root.visible = false
            gone.start()
        }
    }
}
