// Start over the whole screen, for a look with startFull in its file: the
// person, search and power at the top right, the groups of tiles side by side
// and, one press lower, every app from A to Z in columns. Typing goes to
// Search (the frame does that).
//
// The frame (StartFrame.qml) uses the same names as start/StartView.qml:
//   signal requestClose(), signal requestSearch(string),
//   property string pendingText, property var backend, reset()
import QtQuick
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import org.raye.ui
import org.raye.shell

import ".."
import "../start"
import "../start10"
import "../menulogic.js" as Menu
import "../tileslogic.js" as Tiles

FocusScope {
    id: view

    signal requestClose()
    signal requestSearch(string text)
    property string pendingText: ""
    property var backend: null
    property bool allApps: false

    readonly property var user: backend ? backend.user : null
    readonly property string fullName: user ? (user.fullName || user.loginName || "") : ""
    // a small screen gets smaller tiles and sides
    readonly property bool roomy: height >= 700
    readonly property int side: Math.round(Math.max(24, Math.min(120, width * 0.06)))
    readonly property int cell: roomy ? 62 : 50
    readonly property int headHeight: roomy ? 132 : 88

    property var shownPins: []
    property var pinInfo: ({})
    readonly property var tileGroups: Tiles.groups(ShellSettings.startTiles, shownPins)
    readonly property var faces: Tokens.tileFaces

    function reset() {
        allApps = false
        tiles.currentIndex = 0
        tiles.keysUsed = false
        tiles.forceActiveFocus()
    }
    function show(all) {
        allApps = all
        if (all && backend)
            backend.appsWanted = true
        const target = all ? apps : tiles
        target.forceActiveFocus()
    }

    function readPins() {
        const ids = []
        const info = {}
        for (let i = 0; i < pinRows.count; ++i) {
            const o = pinRows.objectAt(i)
            if (!o)
                continue
            const id = Menu.pinId(o.favoriteId)
            if (id === "" || info[id])
                continue
            ids.push(id)
            info[id] = { name: o.name, icon: o.icon, row: i }
        }
        shownPins = ids
        pinInfo = info
    }
    Instantiator {
        id: pinRows
        model: view.backend ? view.backend.pinnedModel : null
        delegate: QtObject {
            required property var model
            readonly property string favoriteId: model.favoriteId || ""
            readonly property string name: model.display || ""
            readonly property var icon: model.decoration || ""
        }
        onObjectAdded: Qt.callLater(view.readPins)
        onObjectRemoved: Qt.callLater(view.readPins)
    }
    function saveTiles(groups) {
        if (backend)
            backend.setTiles(Tiles.serialize(groups))
    }

    // Tab and Shift+Tab: the page, its button, the person, search, power
    function cycle(step) {
        const chain = [allApps ? apps : tiles, pageButton, account, search, power]
        let i = chain.findIndex(it => it.activeFocus)
        i = (i + step + chain.length) % chain.length
        chain[i].forceActiveFocus(Qt.TabFocusReason)
    }
    Keys.onTabPressed: cycle(1)
    Keys.onBacktabPressed: cycle(-1)
    Keys.onPressed: event => {
        if (event.key === Qt.Key_Escape && allApps) {
            show(false)
            event.accepted = true
        }
    }

    AppMenu {
        id: appMenu
        backend: view.backend
    }
    TileMenu {
        id: tileMenu
        backend: view.backend
        onResize: (id, size) => view.saveTiles(Tiles.setSize(view.tileGroups, id, size))
    }
    AccountMenu {
        id: accountMenu
        backend: view.backend
    }
    PowerMenu {
        id: powerMenu
        backend: view.backend
    }

    component FlatButton: T.AbstractButton {
        id: b
        property string tip: ""
        implicitWidth: Math.max(44, contentItem.implicitWidth + leftPadding + rightPadding)
        implicitHeight: 44
        hoverEnabled: true
        focusPolicy: Qt.TabFocus
        Accessible.name: tip
        Keys.onReturnPressed: clicked()
        Keys.onEnterPressed: clicked()
        background: Rectangle {
            color: b.down ? ShellTokens.pressFill : b.hovered ? ShellTokens.hoverFill : "transparent"
            FocusRing { radius: 0; target: b }
        }
        RayeTooltip {
            text: b.tip
            visible: b.hovered && b.tip !== "" && b.text === ""
        }
    }

    Text {
        id: heading
        objectName: "fullHeading"
        anchors { left: parent.left; leftMargin: view.side; right: tools.left; rightMargin: 24; bottom: page.top; bottomMargin: view.roomy ? 28 : 12 }
        text: view.allApps ? i18nd("raye_shell_start", "All apps") : i18nd("raye_shell_start", "Start")
        elide: Text.ElideRight
        color: ShellTokens.text
        font.family: Tokens.title.family
        font.pixelSize: view.roomy ? 48 : 34
        font.weight: Font.Light
        Accessible.role: Accessible.Heading
    }

    Row {
        id: tools
        anchors { right: parent.right; rightMargin: view.side; verticalCenter: heading.verticalCenter }
        spacing: 4

        FlatButton {
            id: account
            objectName: "accountButton"
            text: view.fullName
            tip: view.fullName
            leftPadding: 12
            rightPadding: 8
            Accessible.role: Accessible.ButtonMenu
            onClicked: accountMenu.popup(account, 0, account.height)
            contentItem: Row {
                spacing: 12
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: view.fullName
                    width: Math.min(implicitWidth, 260)
                    elide: Text.ElideRight
                    font: Tokens.subtitle
                    color: ShellTokens.text
                }
                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 36
                    height: 36
                    color: ShellTokens.accent
                    Text {
                        anchors.centerIn: parent
                        text: view.fullName.charAt(0).toUpperCase()
                        font: Tokens.bodyStrong
                        color: ShellTokens.textOnAccent
                    }
                    Image {
                        anchors.fill: parent
                        source: view.user && view.user.faceIconUrl ? view.user.faceIconUrl : ""
                        sourceSize: Qt.size(72, 72)
                        fillMode: Image.PreserveAspectCrop
                    }
                }
            }
        }
        FlatButton {
            id: search
            objectName: "fullSearch"
            tip: i18nd("raye_shell_start", "Search")
            onClicked: view.requestSearch("")
            contentItem: Item {
                implicitWidth: 22
                SearchGlyph {
                    anchors.centerIn: parent
                    width: 22
                    height: 22
                    color: ShellTokens.text
                }
            }
        }
        FlatButton {
            id: power
            objectName: "powerButton"
            tip: i18nd("raye_shell_start", "Power")
            Accessible.role: Accessible.ButtonMenu
            onClicked: powerMenu.popup(power, power.width - powerMenu.width, power.height)
            contentItem: Item {
                implicitWidth: 22
                Kirigami.Icon {
                    anchors.centerIn: parent
                    width: 22
                    height: 22
                    source: "system-shutdown"
                    color: ShellTokens.text
                    isMask: true
                }
                Rectangle {
                    visible: (view.backend && view.backend.updatesReady === true) || ShellSettings.restartNeeded !== ""
                    x: 26
                    width: 8
                    height: 8
                    color: ShellTokens.accent
                }
            }
        }
    }

    Item {
        id: page
        anchors { fill: parent; topMargin: view.headHeight; leftMargin: view.side; rightMargin: view.side; bottomMargin: 72 }

        TileArea {
            id: tiles
            objectName: "tileArea"
            anchors.fill: parent
            visible: !view.allApps
            focus: true
            cell: view.cell
            faces: view.faces
            groups: view.tileGroups
            info: view.pinInfo
            columns: Math.max(1, Math.floor((width + Tiles.groupGap) / (groupWidth + Tiles.groupGap)))
            backend: view.backend
            onEdited: groups => view.saveTiles(groups)
            onLaunch: id => {
                const app = view.pinInfo[id]
                if (app)
                    view.backend.trigger(view.backend.pinnedModel, app.row)
            }
            onMenuRequested: (id, size, at) => tileMenu.openFor(id, size, view.mapFromGlobal(at.x, at.y))
        }

        // every app in columns, read downwards, under its letter
        GridView {
            id: apps
            objectName: "fullApps"
            anchors.fill: parent
            visible: view.allApps
            clip: true
            flow: GridView.FlowTopToBottom
            boundsBehavior: Flickable.StopAtBounds
            cellWidth: Math.min(280, width)
            cellHeight: 52
            model: view.allApps ? Menu.withHeaders(view.backend ? view.backend.apps : []) : []
            currentIndex: 1
            property bool keysUsed: false
            readonly property int perColumn: Math.max(1, Math.floor(height / cellHeight))

            function launch(entry) {
                if (entry && entry.app)
                    view.backend.launchApp(entry.app)
            }
            // over a letter to the app after it
            function step(d) {
                let i = Math.max(0, Math.min(count - 1, currentIndex + d))
                if (model[i] && !model[i].app)
                    i += d < 0 && i > 0 ? -1 : 1
                keysUsed = true
                currentIndex = Math.max(0, Math.min(count - 1, i))
            }
            Keys.onPressed: event => {
                const moves = { [Qt.Key_Down]: 1, [Qt.Key_Up]: -1, [Qt.Key_Right]: perColumn, [Qt.Key_Left]: -perColumn }
                if (moves[event.key] !== undefined)
                    step(moves[event.key])
                else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter)
                    launch(model[currentIndex])
                else if (event.key === Qt.Key_Menu && currentItem && model[currentIndex].app)
                    appMenu.openFor(model[currentIndex].app.favoriteId, false, currentItem.mapToItem(view, 48, 40))
                else
                    return
                event.accepted = true
            }
            // the wheel moves along the columns
            WheelHandler {
                onWheel: event => {
                    const d = event.angleDelta.y !== 0 ? event.angleDelta.y : event.angleDelta.x
                    apps.contentX = Math.max(0, Math.min(Math.max(0, apps.contentWidth - apps.width), apps.contentX - d))
                }
            }

            delegate: Item {
                id: entry
                required property int index
                required property var modelData
                readonly property bool letter: modelData.header !== undefined
                readonly property string name: letter ? modelData.header : modelData.app.name
                width: apps.cellWidth
                height: apps.cellHeight
                Accessible.role: letter ? Accessible.Heading : Accessible.Button
                Accessible.name: name
                Accessible.onPressAction: apps.launch(modelData)

                Rectangle {
                    anchors { fill: parent; rightMargin: 12; topMargin: 2; bottomMargin: 2 }
                    visible: !entry.letter
                    color: rowMouse.pressed ? ShellTokens.pressFill : rowMouse.containsMouse ? ShellTokens.hoverFill : "transparent"
                    FocusRing {
                        radius: 0
                        shown: apps.activeFocus && apps.keysUsed && apps.currentIndex === entry.index
                        says: entry.name
                    }
                }
                Rectangle {
                    id: plate
                    visible: !entry.letter
                    x: 4
                    anchors.verticalCenter: parent.verticalCenter
                    width: 40
                    height: 40
                    color: view.faces.length > 0 ? view.faces[entry.index % view.faces.length] : ShellTokens.tileFill
                    Kirigami.Icon {
                        anchors.centerIn: parent
                        width: 28
                        height: 28
                        source: entry.letter ? "" : entry.modelData.app.icon
                    }
                }
                Text {
                    anchors { left: entry.letter ? parent.left : plate.right; leftMargin: entry.letter ? 4 : 12; right: parent.right; rightMargin: 20; verticalCenter: parent.verticalCenter }
                    text: entry.name
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    font: entry.letter ? Tokens.subtitle : Tokens.body
                    color: ShellTokens.text
                }
                MouseArea {
                    id: rowMouse
                    anchors.fill: parent
                    enabled: !entry.letter
                    hoverEnabled: true
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    onClicked: event => {
                        if (event.button === Qt.RightButton)
                            appMenu.openFor(entry.modelData.app.favoriteId, false, mapToItem(view, event.x, event.y))
                        else
                            apps.launch(entry.modelData)
                    }
                }
            }
        }
    }

    // to every app, and back to the tiles
    FlatButton {
        id: pageButton
        objectName: "fullPageButton"
        anchors { left: parent.left; leftMargin: view.side - 8; bottom: parent.bottom; bottomMargin: 14 }
        text: view.allApps ? i18nd("raye_shell_start", "Start") : i18nd("raye_shell_start", "All apps")
        tip: text
        leftPadding: 8
        rightPadding: 14
        onClicked: view.show(!view.allApps)
        contentItem: Row {
            spacing: 12
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: 28
                height: 28
                color: ShellTokens.accent
                Kirigami.Icon {
                    anchors.centerIn: parent
                    width: 16
                    height: 16
                    source: view.allApps ? "go-up" : "go-down"
                    color: ShellTokens.textOnAccent
                    isMask: true
                }
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: pageButton.text
                font: Tokens.bodyStrong
                color: ShellTokens.text
            }
        }
    }
}
