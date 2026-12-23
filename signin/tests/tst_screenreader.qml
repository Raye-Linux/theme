import QtQuick
import QtTest
import org.raye.signin
import "Setup.js" as Setup

// The screen reader on the lock and sign-in screens: the row and the
// shortcut start it the way each screen can, and while one runs nothing on
// the screen gives it a password to read.
TestCase {
    id: test
    name: "ScreenReader"
    width: 800
    height: 600
    when: windowShown
    // a TestCase is hidden by default, and so is everything made in it
    visible: true

    // stands in for the session bus
    Component {
        id: busComponent
        QtObject {
            property bool enabled: false
            property var calls: []
            property var refuses: []
            function call(message, failed) {
                calls = calls.concat([message])
                if (refuses.indexOf(message.path) >= 0)
                    failed()
            }
        }
    }
    Component { id: fieldComponent; PasswordField {} }
    Component { id: flyoutComponent; AccessFlyout { anchorItem: test } }
    Component { id: recoveryComponent; RecoveryView { width: 700; height: 560 } }

    property var bus: null

    function initTestCase() {
        Setup.assets(RayePalette)
        Strings.lang = "en"
    }
    function init() {
        bus = createTemporaryObject(busComponent, test)
        ScreenReader.bus = bus
        ScreenReader.signIn = false
        ScreenReader.wanted = false
    }
    function cleanup() {
        ScreenReader.bus = null
        ScreenReader.signIn = false
        ScreenReader.wanted = false
    }

    function test_lockScreenAsksTheDesktop() {
        ScreenReader.toggle()
        compare(bus.calls.length, 1)
        compare(bus.calls[0].path, "/component/org_raye_screen_reader_desktop")
        compare(bus.calls[0].member, "invokeShortcut")
        compare(bus.calls[0].text, ["_launch"])
        verify(ScreenReader.on, "on at once: nothing shows a password while it starts")
        bus.enabled = true
        verify(ScreenReader.on)
        ScreenReader.toggle()
        compare(bus.calls.length, 2)
        verify(ScreenReader.on, "still running until it says it stopped")
        bus.enabled = false
        verify(!ScreenReader.on)
    }

    // a desktop without Raye's own entry: Plasma's accessibility service
    function test_lockScreenFallsBackToPlasma() {
        bus.refuses = ["/component/org_raye_screen_reader_desktop"]
        ScreenReader.toggle()
        compare(bus.calls.length, 2)
        compare(bus.calls[1].path, "/component/kaccess")
        compare(bus.calls[1].text, ["Toggle Screen Reader On and Off"])
    }

    function test_signInScreenStartsItsOwn() {
        ScreenReader.signIn = true
        ScreenReader.toggle()
        compare(bus.calls[0].member, "StartUnit")
        compare(bus.calls[0].text, ["raye-signin-reader.service", "replace"])
        bus.enabled = true
        ScreenReader.toggle()
        compare(bus.calls[1].member, "StopUnit")
        compare(bus.calls[1].text, ["raye-signin-reader.service", "replace"])
    }

    function test_oneThatNeverComesIsNotOn() {
        ScreenReader.patience = 50
        ScreenReader.toggle()
        verify(ScreenReader.on)
        tryVerify(() => !ScreenReader.on)
        ScreenReader.patience = 60000
    }

    function test_noBusNoRow() {
        ScreenReader.bus = null
        verify(!ScreenReader.available)
        ScreenReader.toggle()
        verify(!ScreenReader.on)
        var f = createTemporaryObject(flyoutComponent, test)
        verify(f.rows.every(r => r.id !== "reader"))
    }

    function test_row() {
        var f = createTemporaryObject(flyoutComponent, test)
        var row = f.rows.filter(r => r.id === "reader")[0]
        verify(row)
        compare(row.text, "Screen reader")
        compare(row.checked, false)
        f.triggered("reader")
        compare(bus.calls.length, 1)
        compare(f.rows.filter(r => r.id === "reader")[0].checked, true)
    }

    // a menu row has the real focus and the state it shows: that is what a
    // reader announces, also after the switch was used
    function test_menuRowsAreAnnounced() {
        var f = createTemporaryObject(flyoutComponent, test)
        f.open()
        tryVerify(() => f.opened)
        var face = i => findChild(f.contentItem, "face" + i)
        tryVerify(() => face(0).activeFocus)
        compare(face(0).Accessible.name, "Screen reader")
        compare(face(0).Accessible.checked, false)
        keyClick(Qt.Key_Down)
        verify(face(1).activeFocus)
        keyClick(Qt.Key_Up)
        keyClick(Qt.Key_Space)
        compare(bus.calls.length, 1, "asked once")
        bus.enabled = true
        tryVerify(() => face(0) && face(0).activeFocus)
        compare(face(0).Accessible.checked, true)
        keyClick(Qt.Key_Down)
        keyClick(Qt.Key_Down)
        keyClick(Qt.Key_Return)
        verify(RayePalette.largerText)
        tryVerify(() => face(2) && face(2).activeFocus)
        keyClick(Qt.Key_Space)
        verify(!RayePalette.largerText)
        f.close()
        tryVerify(() => !f.visible)
        f.open()
        tryVerify(() => face(0) && face(0).activeFocus)
    }

    // The eye showed the password to the reader too, letter by letter.
    function test_passwordIsNeverShownToAReader() {
        var f = createTemporaryObject(fieldComponent, test)
        var input = findChild(f, "input")
        var eye = findChild(f, "reveal")
        f.text = "secret"
        verify(eye.visible)
        f.revealed = true
        compare(input.echoMode, TextInput.Normal)
        bus.enabled = true
        compare(input.echoMode, TextInput.Password)
        compare(f.revealed, false)
        verify(!eye.visible)
        f.revealed = true
        compare(input.echoMode, TextInput.Password)
        bus.enabled = false
        compare(input.echoMode, TextInput.Password, "it does not come back by itself")
        compare(f.text, "secret")
    }

    // shown or not, it is a password box: keys typed in it are not spoken
    function test_aShownPasswordIsStillAPasswordBox() {
        var f = createTemporaryObject(fieldComponent, test)
        f.text = "secret"
        f.revealed = true
        verify(findChild(f, "input").Accessible.passwordEdit)
    }
}
