// org.raye.ui follows rayeshellrc [Appearance] Look through its plugin:
// run with XDG_CONFIG_HOME=tests/qml-look/config (Look=10).
import QtQuick
import QtTest
import org.raye.ui

TestCase {
    name: "RayeUiLook"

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
