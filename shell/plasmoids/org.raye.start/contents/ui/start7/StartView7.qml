// Start in the Windows 7 look: two columns. On the left a panel with the
// pinned programs, then the most used ones, "All programs" (the whole list,
// A to Z, in the same panel) and the search box at the bottom; what it
// finds shows in the panel too, in the place of the list. On the right, on the glass: the picture and name of the person, their folders,
// Settings, and Shut down with its menu.
//
// The frame (StartFrame.qml) uses the same names as start/StartView.qml:
//   signal requestClose(), signal requestSearch(string),
//   property string pendingText, property var backend, reset();
// it searches itself: search(text) puts the keys in the box and adds text
import QtQuick
import org.kde.kirigami as Kirigami
import org.raye.ui
import org.raye.shell

import ".."
import "../start"
import "../search"
import "../menulogic.js" as Menu
import "../startlogic.js" as Logic

FocusScope {
    id: view

    signal requestClose()
    signal requestSearch(string text)
    property string pendingText: ""
    property var backend: null

    // the whole list of programs instead of the pinned and most used ones
    property bool allPrograms: false
    // what is typed in the box, and what it finds
    readonly property bool searching: searchField.text.trim() !== ""

    readonly property var user: backend ? backend.user : null
    readonly property string fullName: user ? (user.fullName || user.loginName || "") : ""
    readonly property url face: user && user.faceIconUrl ? user.faceIconUrl : ""
    readonly property bool updatesReady: backend ? backend.updatesReady === true : false

    // the rows of the left panel: pins first, then the most used programs
    // that are not pinned, as many as fit
    property var pinRowsData: []
    property var usedRowsData: []
    readonly property int rowsThatFit: Math.max(1, Math.floor(programs.height / Logic.w7.rowHeight))
    readonly property var programRows: Logic.programRows7(pinRowsData, ShellSettings.startMostUsed ? usedRowsData : [], rowsThatFit)

    function reset() {
        allPrograms = false
        programs.currentIndex = 0
        programs.keysUsed = false
        searchField.text = ""
        programs.forceActiveFocus()
    }
    function search(text) {
        searchField.forceActiveFocus()
        searchField.text += text
        searchField.cursorPosition = searchField.text.length
    }

    SearchResults {
        id: found
        query: searchField.text
        backend: view.backend
        // the keys stay in the box: a screen reader is told of the result
        readonly property string currentName: current ? current.name : ""
        onCurrentNameChanged: telling.restart()
    }
    Timer {
        id: telling
        interval: 250 // the results come in several steps
        onTriggered: if (found.currentName !== "" && searchField.activeFocus) searchField.Accessible.announce(found.currentName)
    }

    function readRows(source) {
        const out = []
        for (let i = 0; i < source.count; ++i) {
            const o = source.objectAt(i)
            if (o && o.name !== "")
                out.push({ id: Menu.pinId(o.favoriteId), name: o.name, icon: o.icon, row: i })
        }
        return out
    }
    Instantiator {
        id: pinSource
        model: view.backend ? view.backend.pinnedModel : null
        delegate: QtObject {
            required property var model
            readonly property string favoriteId: model.favoriteId || ""
            readonly property string name: model.display || ""
            readonly property var icon: model.decoration || ""
        }
        onObjectAdded: Qt.callLater(() => view.pinRowsData = view.readRows(pinSource))
        onObjectRemoved: Qt.callLater(() => view.pinRowsData = view.readRows(pinSource))
    }
    Instantiator {
        id: usedSource
        model: view.backend ? view.backend.mostUsedApps : null
        delegate: QtObject {
            required property var model
            readonly property string favoriteId: model.favoriteId || ""
            readonly property string name: model.display || ""
            readonly property var icon: model.decoration || ""
        }
        onObjectAdded: Qt.callLater(() => view.usedRowsData = view.readRows(usedSource))
        onObjectRemoved: Qt.callLater(() => view.usedRowsData = view.readRows(usedSource))
    }

    function launchRow(entry) {
        if (!backend || !entry)
            return
        if (entry.kind === "pin")
            backend.trigger(backend.pinnedModel, entry.row)
        else
            backend.trigger(backend.mostUsedApps, entry.row)
    }

    function showMenu(id, globalPoint) {
        const p = view.mapFromGlobal(globalPoint.x, globalPoint.y)
        appMenu.openFor(id, false, p)
    }

    // Tab and Shift+Tab: the programs, the search box, the right column, Shut down
    function cycle(step) {
        const chain = [view.searching ? null : view.allPrograms ? allLoader.item : programs, view.searching ? null : allButton, searchField, links, shutDown, powerArrow].filter(i => i)
        let i = chain.findIndex(it => it.activeFocus)
        i = (i + step + chain.length) % chain.length
        chain[i].forceActiveFocus(Qt.TabFocusReason)
    }
    Keys.onTabPressed: cycle(1)
    Keys.onBacktabPressed: cycle(-1)
    Keys.onPressed: event => {
        if (event.key === Qt.Key_Escape && view.searching) {
            searchField.text = ""
            event.accepted = true
        } else if (event.key === Qt.Key_Escape && view.allPrograms) {
            view.allPrograms = false
            programs.forceActiveFocus()
            event.accepted = true
        }
    }

    AppMenu {
        id: appMenu
        backend: view.backend
    }
    PowerMenu {
        id: powerMenu
        backend: view.backend
    }

    // the box around a row under the pointer or the keys: a soft fill of the
    // accent with a line around it
    component Highlight: Rectangle {
        property bool pressed: false
        radius: 3
        border.width: 1
        border.color: Qt.alpha(ShellTokens.accent, 0.55)
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.alpha(ShellTokens.accent, pressed ? 0.22 : 0.08) }
            GradientStop { position: 1; color: Qt.alpha(ShellTokens.accent, pressed ? 0.34 : 0.22) }
        }
    }

    // ---- left: the panel ------------------------------------------------
    Rectangle {
        id: panel
        objectName: "start7Panel"
        anchors { left: parent.left; top: parent.top; bottom: parent.bottom; margins: Logic.w7.pad }
        width: Logic.w7.leftWidth
        radius: 4
        color: Tokens.bgCardSolid
        border.width: 1
        border.color: Tokens.strokeControlSolid

        ListView {
            id: programs
            objectName: "start7Programs"
            anchors { left: parent.left; right: parent.right; top: parent.top; bottom: allButton.top; margins: 5; bottomMargin: 4 }
            visible: !view.allPrograms && !view.searching
            focus: !view.allPrograms
            clip: true
            interactive: false
            model: view.programRows
            property bool keysUsed: false
            onCurrentIndexChanged: if (keysUsed && activeFocus && currentIndex >= 0) Accessible.announce(view.programRows[currentIndex].name)
            Keys.onUpPressed: { keysUsed = true; decrementCurrentIndex() }
            Keys.onDownPressed: {
                keysUsed = true
                if (currentIndex === count - 1)
                    allButton.forceActiveFocus(Qt.TabFocusReason)
                else
                    incrementCurrentIndex()
            }
            Keys.onRightPressed: links.forceActiveFocus(Qt.TabFocusReason)
            Keys.onReturnPressed: view.launchRow(view.programRows[currentIndex])
            Keys.onEnterPressed: view.launchRow(view.programRows[currentIndex])

            delegate: Item {
                id: row
                required property int index
                required property var modelData
                objectName: modelData.kind === "pin" ? "start7Pinned" : "start7MostUsed"
                readonly property string name: modelData.name
                width: ListView.view.width
                height: Logic.w7.rowHeight
                Accessible.role: Accessible.MenuItem
                Accessible.name: modelData.name

                // the line between the pinned programs and the most used ones
                Rectangle {
                    visible: row.modelData.first === true && row.index > 0
                    anchors { left: parent.left; right: parent.right; top: parent.top; leftMargin: 4; rightMargin: 4 }
                    height: 1
                    color: ShellTokens.separator
                }
                Highlight {
                    anchors { fill: parent; topMargin: 1; bottomMargin: 1 }
                    visible: rowMouse.containsMouse || (programs.keysUsed && programs.activeFocus && programs.currentIndex === row.index)
                    pressed: rowMouse.pressed
                }
                Kirigami.Icon {
                    id: rowIcon
                    anchors { left: parent.left; leftMargin: 6; verticalCenter: parent.verticalCenter }
                    width: Logic.w7.iconSize
                    height: Logic.w7.iconSize
                    source: row.modelData.icon
                }
                Text {
                    anchors { left: rowIcon.right; leftMargin: 9; right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
                    text: row.modelData.name
                    font: Tokens.body
                    color: ShellTokens.text
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                }
                MouseArea {
                    id: rowMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    onClicked: mouse => {
                        if (mouse.button === Qt.RightButton)
                            view.showMenu(row.modelData.id, mapToGlobal(mouse.x, mouse.y))
                        else
                            view.launchRow(row.modelData)
                    }
                }
            }
        }

        // every program, A to Z, in the place of the list
        Loader {
            id: allLoader
            anchors.fill: programs
            active: view.allPrograms
            visible: active && !view.searching
            focus: view.allPrograms
            sourceComponent: AllAppsView {
                objectName: "allApps"
                backend: view.backend
                viewKind: "list"
                focus: true
                onMenuRequested: (app, at) => view.showMenu(app.favoriteId, at)
            }
            onLoaded: item.forceActiveFocus()
        }

        // what the search box finds, in the place of the lists
        Text {
            objectName: "start7NoResults"
            anchors { left: results.left; right: results.right; top: results.top; margins: 8 }
            visible: view.searching && found.nothing
            text: i18nd("raye_shell_start", "No results for “%1”", searchField.text.trim())
            font: Tokens.body
            color: ShellTokens.textSecondary
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
        }
        ListView {
            id: results
            objectName: "start7Results"
            anchors { left: parent.left; right: parent.right; top: parent.top; bottom: searchBox.top; margins: 5; bottomMargin: 6 }
            visible: view.searching
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: view.searching ? found.rows : []
            currentIndex: found.currentIndex
            onCurrentIndexChanged: if (currentIndex >= 0) positionViewAtIndex(currentIndex, ListView.Contain)
            delegate: Item {
                id: hit
                required property int index
                required property var modelData
                readonly property bool isHeader: modelData.header !== undefined
                readonly property string name: isHeader ? found.title(modelData.header) : modelData.item.name
                objectName: isHeader ? "start7ResultHeader" : "start7Result"
                width: ListView.view.width
                height: isHeader ? Logic.w7.resultHeaderHeight : Logic.w7.resultHeight
                Accessible.role: isHeader ? Accessible.Heading : Accessible.MenuItem
                Accessible.name: name

                Highlight {
                    anchors.fill: parent
                    visible: !hit.isHeader && (hitMouse.containsMouse || found.currentIndex === hit.index)
                    pressed: hitMouse.pressed
                }
                Kirigami.Icon {
                    id: hitIcon
                    visible: !hit.isHeader
                    anchors { left: parent.left; leftMargin: 8; verticalCenter: parent.verticalCenter }
                    width: 16
                    height: 16
                    source: hit.isHeader ? "" : hit.modelData.item.icon
                }
                Text {
                    anchors { left: hit.isHeader ? parent.left : hitIcon.right; leftMargin: 8; right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
                    text: hit.name
                    font: hit.isHeader ? Tokens.caption : Tokens.body
                    color: hit.isHeader ? ShellTokens.textSecondary : ShellTokens.text
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                }
                MouseArea {
                    id: hitMouse
                    anchors.fill: parent
                    enabled: !hit.isHeader
                    hoverEnabled: true
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    onClicked: mouse => {
                        found.currentIndex = hit.index
                        const app = Menu.pinId(hit.modelData.item.favoriteId)
                        if (mouse.button === Qt.LeftButton)
                            found.open(hit.modelData.item)
                        else if (app !== "")
                            view.showMenu(app, mapToGlobal(mouse.x, mouse.y))
                    }
                }
            }
        }

        // "All programs", or "Back" while the whole list shows
        Item {
            id: allButton
            objectName: "start7AllPrograms"
            anchors { left: parent.left; right: parent.right; bottom: searchBox.top; margins: 5; bottomMargin: 5 }
            height: Logic.w7.allProgramsHeight
            visible: !view.searching
            activeFocusOnTab: true
            Accessible.role: Accessible.Button
            Accessible.name: allLabel.text
            function toggle() {
                view.allPrograms = !view.allPrograms
                if (!view.allPrograms)
                    programs.forceActiveFocus()
            }
            Keys.onReturnPressed: toggle()
            Keys.onEnterPressed: toggle()
            Keys.onSpacePressed: toggle()
            Keys.onUpPressed: (view.allPrograms ? allLoader.item : programs).forceActiveFocus(Qt.TabFocusReason)
            Keys.onDownPressed: searchField.forceActiveFocus(Qt.TabFocusReason)

            Rectangle {
                anchors { left: parent.left; right: parent.right; top: parent.top; topMargin: -3 }
                height: 1
                color: ShellTokens.separator
            }
            Highlight {
                anchors.fill: parent
                visible: allMouse.containsMouse || allButton.activeFocus
                pressed: allMouse.pressed
            }
            // a small triangle: to the right for the list, to the left for the way back
            Canvas {
                id: arrow
                anchors { left: parent.left; leftMargin: 12; verticalCenter: parent.verticalCenter }
                width: 8
                height: 10
                property color ink: ShellTokens.text
                property bool back: view.allPrograms
                onInkChanged: requestPaint()
                onBackChanged: requestPaint()
                onPaint: {
                    const c = getContext("2d")
                    c.reset()
                    c.fillStyle = ink
                    c.beginPath()
                    if (back) {
                        c.moveTo(width, 0); c.lineTo(0, height / 2); c.lineTo(width, height)
                    } else {
                        c.moveTo(0, 0); c.lineTo(width, height / 2); c.lineTo(0, height)
                    }
                    c.closePath()
                    c.fill()
                }
            }
            Text {
                id: allLabel
                anchors { left: arrow.right; leftMargin: 10; right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
                text: view.allPrograms ? i18ndc("raye_shell_start", "back to the pinned programs", "Back")
                                       : i18nd("raye_shell_start", "All programs")
                font: Tokens.bodyStrong
                color: ShellTokens.text
                elide: Text.ElideRight
            }
            MouseArea {
                id: allMouse
                anchors.fill: parent
                hoverEnabled: true
                onClicked: allButton.toggle()
            }
        }

        // the search box
        Rectangle {
            id: searchBox
            objectName: "start7SearchBox"
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 7 }
            height: Logic.w7.searchHeight
            radius: 2
            color: Tokens.fillInputActive
            border.width: 1
            border.color: searchField.activeFocus ? ShellTokens.accent : Tokens.strokeControlSolid

            TextInput {
                id: searchField
                objectName: "start7SearchField"
                anchors { left: parent.left; right: glyph.left; verticalCenter: parent.verticalCenter; leftMargin: 8; rightMargin: 6 }
                font: Tokens.body
                color: ShellTokens.text
                clip: true
                activeFocusOnTab: true
                maximumLength: 256
                selectByMouse: true
                Accessible.role: Accessible.EditableText
                Accessible.name: hint.text
                Keys.onDownPressed: if (view.searching) found.step(1)
                Keys.onUpPressed: view.searching ? found.step(-1) : allButton.forceActiveFocus(Qt.TabFocusReason)
                Keys.onReturnPressed: found.open(found.current)
                Keys.onEnterPressed: found.open(found.current)
                Text {
                    id: hint
                    anchors.fill: parent
                    visible: searchField.text === ""
                    text: i18nd("raye_shell_start", "Search programs and files")
                    font: Tokens.body
                    color: ShellTokens.textSecondary
                    elide: Text.ElideRight
                    verticalAlignment: Text.AlignVCenter
                }
            }
            SearchGlyph {
                id: glyph
                anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
                width: 14
                height: 14
                color: ShellTokens.textSecondary
            }
            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.LeftButton
                cursorShape: Qt.IBeamCursor
                onClicked: searchField.forceActiveFocus()
            }
        }
    }

    // ---- right: on the glass ---------------------------------------------
    Item {
        id: side
        objectName: "start7Side"
        anchors { left: panel.right; leftMargin: Logic.w7.gap; right: parent.right; rightMargin: Logic.w7.pad
                  top: parent.top; bottom: parent.bottom; topMargin: Logic.w7.pad; bottomMargin: Logic.w7.pad }

        // the picture of the person, in a small glass frame
        Rectangle {
            id: picture
            objectName: "start7Picture"
            anchors { top: parent.top; horizontalCenter: parent.horizontalCenter }
            width: Logic.w7.pictureSize
            height: Logic.w7.pictureSize
            radius: 5
            color: Qt.alpha(ShellTokens.text, 0.10)
            border.width: 1
            border.color: ShellTokens.stroke

            Rectangle {
                anchors { fill: parent; margins: 4 }
                radius: 3
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: Tokens.brandViolet }
                    GradientStop { position: 1; color: Tokens.brandMagenta }
                }
                visible: faceImage.status !== Image.Ready
                Text {
                    anchors.centerIn: parent
                    text: view.fullName.length > 0 ? view.fullName.charAt(0).toUpperCase() : ""
                    font: Tokens.subtitle
                    color: "#ffffff"
                }
            }
            Image {
                id: faceImage
                anchors { fill: parent; margins: 4 }
                source: view.face
                sourceSize: Qt.size(2 * width, 2 * height)
                fillMode: Image.PreserveAspectCrop
                visible: status === Image.Ready
            }
        }

        // the name, then the folders and Settings; lines between the groups
        ListView {
            id: links
            objectName: "start7Links"
            anchors { left: parent.left; right: parent.right; top: picture.bottom; topMargin: 8; bottom: shutDown.top; bottomMargin: 8 }
            interactive: false
            clip: true
            activeFocusOnTab: true
            model: Logic.sideLinks7()
            property bool keysUsed: false
            onActiveFocusChanged: if (activeFocus) { keysUsed = true; say() }
            onCurrentIndexChanged: if (activeFocus) say()
            function say() { Accessible.announce(view.linkName(model[currentIndex])) }
            Keys.onUpPressed: { keysUsed = true; step(-1) }
            Keys.onDownPressed: {
                keysUsed = true
                if (!step(1))
                    shutDown.forceActiveFocus(Qt.TabFocusReason)
            }
            Keys.onLeftPressed: programs.forceActiveFocus(Qt.TabFocusReason)
            Keys.onReturnPressed: view.openLink(model[currentIndex])
            Keys.onEnterPressed: view.openLink(model[currentIndex])
            // the next row that is not a line; false at the end
            function step(by) {
                let i = currentIndex + by
                while (i >= 0 && i < count && model[i] === "") i += by
                if (i < 0 || i >= count)
                    return false
                currentIndex = i
                return true
            }

            delegate: Item {
                id: link
                required property int index
                required property string modelData
                readonly property bool line: modelData === ""
                objectName: line ? "start7Line" : "start7Link"
                readonly property string key: modelData
                width: ListView.view.width
                height: line ? Logic.w7.lineHeight : Logic.w7.linkHeight
                Accessible.role: line ? Accessible.Separator : Accessible.MenuItem
                Accessible.name: label.text

                Rectangle {
                    visible: link.line
                    anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 6; rightMargin: 6 }
                    height: 1
                    color: ShellTokens.separator
                }
                Highlight {
                    anchors.fill: parent
                    visible: !link.line && (linkMouse.containsMouse || (links.keysUsed && links.activeFocus && links.currentIndex === link.index))
                    pressed: linkMouse.pressed
                }
                Text {
                    id: label
                    visible: !link.line
                    anchors { left: parent.left; right: parent.right; leftMargin: 9; rightMargin: 6; verticalCenter: parent.verticalCenter }
                    text: view.linkName(link.modelData)
                    font: link.modelData === "account" ? Tokens.bodyStrong : Tokens.body
                    color: ShellTokens.text
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                }
                MouseArea {
                    id: linkMouse
                    anchors.fill: parent
                    enabled: !link.line
                    hoverEnabled: true
                    onClicked: view.openLink(link.modelData)
                }
            }
        }

        // Shut down, and the arrow with the other ways to leave
        Item {
            id: shutDown
            objectName: "start7ShutDown"
            anchors { left: parent.left; leftMargin: 6; bottom: parent.bottom; bottomMargin: 2 }
            width: Math.min(shutDownLabel.implicitWidth + 24, parent.width - 6 - powerArrow.width - 6)
            height: Logic.w7.powerHeight
            activeFocusOnTab: true
            Accessible.role: Accessible.Button
            Accessible.name: shutDownLabel.text
            function go() {
                if (view.backend)
                    view.backend.power(view.updatesReady ? "update-shutdown" : "shutdown")
            }
            Keys.onReturnPressed: go()
            Keys.onEnterPressed: go()
            Keys.onSpacePressed: go()
            Keys.onUpPressed: links.forceActiveFocus(Qt.TabFocusReason)
            Keys.onRightPressed: powerArrow.forceActiveFocus(Qt.TabFocusReason)

            PowerFace {
                anchors.fill: parent
                hovered: shutDownMouse.containsMouse || shutDown.activeFocus
                pressed: shutDownMouse.pressed
                leftRound: true
            }
            Text {
                id: shutDownLabel
                anchors { fill: parent; leftMargin: 12; rightMargin: 12 }
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                text: i18nd("raye_shell_start", "Shut down")
                font: Tokens.body
                color: ShellTokens.text
                elide: Text.ElideRight
            }
            MouseArea {
                id: shutDownMouse
                anchors.fill: parent
                hoverEnabled: true
                onClicked: shutDown.go()
            }
        }
        Item {
            id: powerArrow
            objectName: "start7PowerArrow"
            anchors { left: shutDown.right; leftMargin: -1; bottom: shutDown.bottom }
            width: 24
            height: shutDown.height
            activeFocusOnTab: true
            Accessible.role: Accessible.ButtonMenu
            Accessible.name: i18nd("raye_shell_start", "Power")
            function open() { powerMenu.popup(powerArrow, 0, -powerMenu.implicitHeight) }
            Keys.onReturnPressed: open()
            Keys.onEnterPressed: open()
            Keys.onSpacePressed: open()
            Keys.onLeftPressed: shutDown.forceActiveFocus(Qt.TabFocusReason)
            Keys.onUpPressed: links.forceActiveFocus(Qt.TabFocusReason)

            PowerFace {
                anchors.fill: parent
                hovered: arrowMouse.containsMouse || powerArrow.activeFocus
                pressed: arrowMouse.pressed
                leftRound: false
            }
            Canvas {
                anchors.centerIn: parent
                width: 6
                height: 8
                property color ink: ShellTokens.text
                onInkChanged: requestPaint()
                onPaint: {
                    const c = getContext("2d")
                    c.reset()
                    c.fillStyle = ink
                    c.beginPath()
                    c.moveTo(0, 0); c.lineTo(width, height / 2); c.lineTo(0, height)
                    c.closePath()
                    c.fill()
                }
            }
            // updates are ready, or something asked for a restart
            Rectangle {
                objectName: "updateDot"
                visible: view.updatesReady || ShellSettings.restartNeeded !== ""
                anchors { right: parent.right; top: parent.top; margins: 3 }
                width: 7
                height: 7
                radius: 3.5
                color: ShellTokens.accent
            }
            MouseArea {
                id: arrowMouse
                anchors.fill: parent
                hoverEnabled: true
                onClicked: powerArrow.open()
            }
        }
    }

    // the face of the two power buttons: a glossy key, joined in the middle
    component PowerFace: Item {
        property bool hovered: false
        property bool pressed: false
        property bool leftRound: true
        Rectangle {
            anchors.fill: parent
            radius: 3
            border.width: 1
            border.color: ShellTokens.stroke
            gradient: Gradient {
                GradientStop { position: 0.00; color: Qt.alpha(ShellTokens.text, pressed ? 0.20 : hovered ? 0.22 : 0.14) }
                GradientStop { position: 0.48; color: Qt.alpha(ShellTokens.text, pressed ? 0.14 : hovered ? 0.12 : 0.06) }
                GradientStop { position: 0.50; color: Qt.alpha(ShellTokens.text, pressed ? 0.10 : hovered ? 0.06 : 0.02) }
                GradientStop { position: 1.00; color: Qt.alpha(ShellTokens.text, pressed ? 0.16 : hovered ? 0.14 : 0.08) }
            }
        }
        // square where the two buttons meet
        Rectangle {
            width: 3
            anchors { top: parent.top; bottom: parent.bottom; topMargin: 1; bottomMargin: 1 }
            x: leftRound ? parent.width - width - 1 : 1
            color: Qt.alpha(ShellTokens.text, hovered ? 0.10 : 0.05)
        }
    }

    function linkName(key) {
        switch (key) {
        case "account": return view.fullName
        case "settings": return i18nd("raye_shell_start", "Settings")
        case "files": return i18nd("raye_shell_start", "Files")
        case "documents": return i18nd("raye_shell_start", "Documents")
        case "downloads": return i18nd("raye_shell_start", "Downloads")
        case "music": return i18nd("raye_shell_start", "Music")
        case "pictures": return i18nd("raye_shell_start", "Pictures")
        case "videos": return i18nd("raye_shell_start", "Videos")
        case "network": return i18nd("raye_shell_start", "Network")
        case "personal": return i18nd("raye_shell_start", "Personal folder")
        }
        return ""
    }
    function openLink(key) {
        if (!backend || !key)
            return
        if (key === "account")
            backend.power("account")
        else
            backend.openFolder(key)
    }
}
