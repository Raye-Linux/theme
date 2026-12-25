// org.raye.ui follows rayeshellrc [Appearance] Look through its plugin:
// run with XDG_CONFIG_HOME=tests/qml-look/config (Look=10).
import QtQuick
import QtTest
import org.raye.ui
import org.raye.ui.effects as Effects

TestCase {
    name: "RayeUiLook"
    when: windowShown
    visible: true
    width: 500
    height: 200

    function test_the_look_comes_from_rayeshellrc() {
        verify(Tokens.lookFollowsShell, "plugin not loaded")
        compare(Tokens.look, "windows10")
        verify(Tokens.windows10)
        compare(Tokens.radiusOverlay, 0)
    }

    function init() { Tokens.forceLook = "windows10" }
    function cleanupTestCase() { Tokens.forceLook = "windows10" }

    function test_a_look_changes_only_what_its_file_names() {
        compare(Tokens.radiusCard, 0)
        compare(Tokens.menuGutter, 34)
        verify(!Tokens.glossy)
        verify(Tokens.menuFill.a > 0)
    }

    // the sign-in keeps its own picture and its blur when a look has none
    Effects.LookReader { id: reader }
    function test_the_dark_picture_of_a_look_only_when_it_is_there() {
        verify(/^file:.*\/wallpapers\/Test-Jpg\/contents\/images_dark\/$/.test(reader.darkPicture("test-jpg")))
        for (const id of ["test-png", "test-gone", "windows11", "no-such-look"])
            compare(reader.darkPicture(id), "", id)
    }

    function test_the_default_look_reads_nothing() {
        Tokens.forceLook = "windows11"
        compare(Object.keys(Tokens._over).length, 0)
        verify(!Tokens.glossy)
        compare(Tokens.menuFill.a, 0)
        compare(Tokens.radiusControl, 4)
        compare(Tokens.radiusOverlay, 8)
        compare(Tokens.radiusCard, 8)
        compare(Tokens.menuItemPadding, 12)
    }

    Component { id: rowFace; RowFace { width: 200; height: 22 } }
    Component { id: columnFace; ColumnFace { width: 90; height: 24 } }
    Component { id: statusLine; StatusLine { width: 400; facts: ["Processes: 84", "CPU usage: 3%"] } }
    Component { id: tabStrip; TabStrip { width: 300; titles: ["One", "Two", "Three"] } }

    // what a program's list, headings, bottom line and pages are in Raye
    function test_the_default_look_keeps_flat_lists() {
        Tokens.forceLook = "windows11"
        compare(Tokens.listFace, null)
        compare(Tokens.columnFace, null)
        compare(Tokens.graphFace, null)
        compare(Tokens.listRowHeight, Tokens.sizeTreeItem)
        compare(Tokens.statusHeight, 0)
        verify(!Tokens.tabsOnTop)
        verify(Qt.colorEqual(Tokens.columnLine, Tokens.strokeDivider))
        const row = createTemporaryObject(rowFace, this)
        verify(Qt.colorEqual(row.color, "transparent"))
        row.hovered = true
        verify(Qt.colorEqual(row.color, Tokens.fillSubtleHover))
        row.selected = true
        verify(Qt.colorEqual(row.color, Tokens.fillSubtleSelected))
        const line = createTemporaryObject(statusLine, this)
        verify(!line.visible)
        compare(line.implicitHeight, 0)
    }

    function test_the_glass_look_has_faces_a_bottom_line_and_tabs() {
        Tokens.forceLook = "windows7"
        verify(Tokens.tabsOnTop)
        const row = createTemporaryObject(rowFace, this)
        compare(row.face, null)
        row.selected = true
        compare(row.face.stops.length, 4)
        const column = createTemporaryObject(columnFace, this)
        compare(column.face.text, Tokens.columnFace.text)
        const line = createTemporaryObject(statusLine, this)
        compare(line.visible, true)
        verify(line.implicitHeight >= 24)
        compare(line.Accessible.name, "Processes: 84, CPU usage: 3%")
    }

    // a missing key is Raye's own value: the retro look names none of these
    function test_a_look_without_the_keys_is_as_in_raye() {
        Tokens.forceLook = "retro"
        compare(Tokens.listFace, null)
        compare(Tokens.statusHeight, 0)
        verify(!Tokens.tabsOnTop)
    }

    SignalSpy { id: chosen; signalName: "chosen" }

    function test_tabs_by_mouse_and_by_keyboard() {
        const strip = createTemporaryObject(tabStrip, this)
        chosen.target = strip
        chosen.clear()
        strip.chosen.connect(index => strip.current = index)
        const row = strip.contentItem.children[0]
        mouseClick(row.children[1])
        compare(strip.current, 1)
        row.children[1].forceActiveFocus()
        keyClick(Qt.Key_Right)
        compare(strip.current, 2)
        keyClick(Qt.Key_Right)
        compare(strip.current, 2)
        keyClick(Qt.Key_Home)
        compare(strip.current, 0)
        verify(row.children[0].activeFocus)
        verify(chosen.count >= 3)
        compare(row.children[0].Accessible.role, Accessible.PageTab)
    }

    function test_a_change_of_look_is_followed_at_once() {
        Tokens.forceLook = "windows7"
        verify(Tokens.glossy)
        compare(Tokens.radiusControl, 3)
        compare(Tokens.menuGutter, 30)
        compare(Tokens.face(false, true, false, false).stops.length, 4)
        Tokens.forceLook = "windows11"
        verify(!Tokens.glossy)
        compare(Tokens.radiusControl, 4)
    }
}
