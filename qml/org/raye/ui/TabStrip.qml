// The pages of a program as tabs along the top, for the looks that have them
// (Tokens.tabsOnTop). Tokens.tabStyle "sheet" draws classic tabs that join
// their page; anything else a flat tab with the accent along its top.
// Left, Right, Home and End move between them, Tab leaves them.
//
//   TabStrip { titles: ["Processes", "Performance"]; current: 0; onChosen: index => ... }
import QtQuick
import QtQuick.Templates as T
import org.raye.ui

Flickable {
    id: strip

    property var titles: []
    property int current: 0
    readonly property bool sheets: (Tokens.tabStyle ?? "") === "sheet"
    signal chosen(int index)

    implicitHeight: Tokens.sizeControlHeight
    implicitWidth: contentWidth
    contentWidth: row.width
    contentHeight: height
    clip: true
    interactive: contentWidth > width
    flickableDirection: Flickable.HorizontalFlick
    boundsBehavior: Flickable.StopAtBounds
    Accessible.role: Accessible.PageTabList

    // a narrow window: the chosen tab is always whole on screen
    function show(tab) {
        if (!tab)
            return
        if (tab.x < contentX)
            contentX = tab.x
        else if (tab.x + tab.width > contentX + width)
            contentX = Math.min(tab.x, tab.x + tab.width - width)
    }
    function step(index) {
        const to = Math.max(0, Math.min(titles.length - 1, index))
        chosen(to)
        tabs.itemAt(to)?.forceActiveFocus(Qt.TabFocusReason)
    }
    onCurrentChanged: show(tabs.itemAt(current))
    onWidthChanged: show(tabs.itemAt(current))

    Row {
        id: row
        height: strip.height
        Repeater {
            id: tabs
            model: strip.titles
            delegate: T.AbstractButton {
                id: tab
                required property int index
                required property string modelData
                readonly property bool selected: strip.current === index

                text: modelData
                // sheets: the chosen one stands a little higher than the others
                y: strip.sheets && !selected ? 2 : 0
                height: strip.height - y
                implicitWidth: label.implicitWidth
                hoverEnabled: true
                focusPolicy: selected ? Qt.StrongFocus : Qt.ClickFocus
                Accessible.role: Accessible.PageTab
                Accessible.name: text
                Accessible.selected: selected
                onClicked: strip.chosen(index)
                Keys.onLeftPressed: strip.step(index - 1)
                Keys.onRightPressed: strip.step(index + 1)
                Keys.onPressed: event => {
                    if (event.key === Qt.Key_Home || event.key === Qt.Key_End) {
                        strip.step(event.key === Qt.Key_Home ? 0 : strip.titles.length - 1)
                        event.accepted = true
                    }
                }

                background: Item {
                    Rectangle {
                        visible: !strip.sheets
                        anchors.fill: parent
                        color: tab.selected ? Tokens.bgLayer : tab.hovered ? Tokens.fillSubtleHover : "transparent"
                        border.width: tab.selected ? 1 : 0
                        border.color: Tokens.strokeCard
                        Rectangle {
                            visible: tab.selected
                            width: parent.width
                            height: 2
                            color: Tokens.accent
                        }
                    }
                    Loader {
                        active: strip.sheets
                        anchors.fill: parent
                        sourceComponent: Rectangle {
                            readonly property var face: tab.selected ? null : Tokens.face(false, true, tab.hovered, false)
                            topLeftRadius: Tokens.radiusControl
                            topRightRadius: Tokens.radiusControl
                            border.width: 1
                            border.color: Tokens.strokeControl
                            color: tab.selected ? Tokens.bgLayerSolid : tab.hovered ? Tokens.fillControlHover : Tokens.fillControl
                            gradient: face ? shades : null
                            Gradient {
                                id: shades
                                GradientStop { position: 0.00; color: Tokens.face(false, true, tab.hovered, false)?.stops[0] ?? "transparent" }
                                GradientStop { position: 0.49; color: Tokens.face(false, true, tab.hovered, false)?.stops[1] ?? "transparent" }
                                GradientStop { position: 0.50; color: Tokens.face(false, true, tab.hovered, false)?.stops[2] ?? "transparent" }
                                GradientStop { position: 1.00; color: Tokens.face(false, true, tab.hovered, false)?.stops[3] ?? "transparent" }
                            }
                            // the chosen sheet is open towards its page
                            Rectangle {
                                visible: tab.selected
                                anchors.bottom: parent.bottom
                                x: 1
                                width: parent.width - 2
                                height: 1
                                color: Tokens.bgLayerSolid
                            }
                        }
                    }
                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: 3
                        visible: tab.visualFocus
                        color: "transparent"
                        border.width: 1
                        border.color: Tokens.focusOuter
                    }
                }
                contentItem: Text {
                    id: label
                    text: tab.text
                    leftPadding: strip.sheets ? Tokens.s4 : Tokens.s5
                    rightPadding: leftPadding
                    font: Tokens.body
                    color: tab.selected || strip.sheets ? Tokens.textPrimary : Tokens.textSecondary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
    }
}
