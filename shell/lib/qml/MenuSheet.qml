// The surface of every menu of the shell: the Raye acrylic, or the plain
// sheet of a look that names one (Tokens.menuFill), with its column for
// the icons and the line at the end of it.
import QtQuick
import org.raye.ui
import org.raye.shell

AcrylicSurface {
    id: sheet

    readonly property bool plain: Tokens.menuFill.a > 0
    radius: plain ? Tokens.menuRadius : ShellTokens.radiusFlyout

    Loader {
        active: sheet.plain
        anchors.fill: parent
        sourceComponent: Rectangle {
            objectName: "menuSheet"
            radius: Tokens.menuRadius
            color: Tokens.menuFill
            border.width: 1
            border.color: Tokens.menuBorder
            Rectangle {
                visible: Tokens.menuGutter > 0
                x: Tokens.sizeMenuPadding + Tokens.menuGutter
                y: Tokens.sizeMenuPadding
                width: 1
                height: parent.height - 2 * y
                color: Tokens.menuGutterLine
            }
        }
    }
}
