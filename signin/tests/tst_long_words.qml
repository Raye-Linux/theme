// The longest words (German, Russian, Hungarian, Ukrainian...) fit the
// sign-in and lock screens: no line is cut, spills out of the space it
// was given or leaves the screen.
import QtQuick
import QtTest
import org.raye.signin
import org.raye.signin.recovery
import "../../lockscreen/hints.js" as Hints
import "Setup.js" as Setup

TestCase {
    id: test
    name: "LongWords"
    width: 800
    height: 600
    when: windowShown
    visible: true

    function initTestCase() {
        Setup.assets(RayePalette)
        Motion.reducedMotion = true
    }

    function cleanupTestCase() {
        Motion.reducedMotion = false
        Strings.lang = ""
    }

    function cleanup() {
        RayePalette.largerText = false
    }

    Component {
        id: columnComponent
        SignInColumn {
            width: 800
            height: 600
            userName: "Alex Martin"
            capsLock: true
            showSwitchUser: true
        }
    }

    Component {
        id: lockComponent
        LockView {
            width: 800
            height: 600
            now: new Date(2026, 9, 28, 9, 41)
            clockRunning: false
        }
    }

    Component {
        id: securityComponent
        SecurityScreen {
            width: 800
            height: 600
            userName: "Alex Martin"
        }
    }

    Component {
        id: statusComponent
        StatusScreen {
            width: 800
            height: 600
        }
    }

    Component {
        id: fakeComponent
        SignInRecovery {}
    }

    Component {
        id: barComponent
        CornerBar {
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: 24
            updatePending: true
            canHibernate: true
        }
    }

    function languages_data() {
        var rows = []
        Strings.languages.forEach(function (l) {
            rows.push({ tag: l, lang: l, larger: false })
            rows.push({ tag: l + ", larger text", lang: l, larger: true })
        })
        return rows
    }

    // every shown text under item: whole, and on the screen
    function check(item, seen) {
        if (!item || !item.visible || item.opacity === 0)
            return
        if (typeof item.truncated === "boolean" && item.text !== "") {
            var at = item.mapToItem(test, 0, 0)
            verify(!item.truncated, "cut: " + item.text)
            verify(item.paintedWidth <= item.width + 1, "spills: " + item.text)
            verify(at.x >= -1 && at.x + item.paintedWidth <= test.width + 1,
                   "off the screen: " + item.text)
            seen.push(item.text)
        }
        for (var i = 0; i < item.children.length; ++i)
            check(item.children[i], seen)
    }

    function fits(component, props, word) {
        var o = createTemporaryObject(component, test, props)
        verify(o)
        waitForRendering(o)
        // the lock view's hint comes after a while: show it now
        for (var i = 0; i < o.children.length; ++i)
            if (o.children[i].waiting === true) {
                o.children[i].waiting = false
                tryVerify(function () { return o.children[i].opacity > 0 })
            }
        var seen = []
        check(o, seen)
        verify(seen.indexOf(word) >= 0, "not looked at: " + word + " in " + seen.join(" | "))
    }

    function test_sign_in_data() { return languages_data() }
    function test_sign_in(data) {
        Strings.lang = data.lang
        RayePalette.largerText = data.larger
        fits(columnComponent, { methodHint: Hints.text("fingerprintRetry", data.lang) },
             Strings.tr.capsLock)
    }

    function test_lock_data() { return languages_data() }
    function test_lock(data) {
        Strings.lang = data.lang
        RayePalette.largerText = data.larger
        fits(lockComponent, {}, Strings.tr.pressKey)
    }

    function test_security_data() { return languages_data() }
    function test_security(data) {
        Strings.lang = data.lang
        RayePalette.largerText = data.larger
        fits(securityComponent, {}, Strings.tr.taskManager)
    }

    function test_status_data() { return languages_data() }
    function test_status(data) {
        Strings.lang = data.lang
        RayePalette.largerText = data.larger
        fits(statusComponent, { mode: "updating" }, Strings.tr.dontTurnOff)
    }

    function test_recovery_data() { return languages_data() }
    function test_recovery(data) {
        Strings.lang = data.lang
        RayePalette.largerText = data.larger
        var fake = createTemporaryObject(fakeComponent, test)
        var c = createTemporaryObject(columnComponent, test, { recovery: fake, capsLock: false })
        verify(c)
        c.openRecovery()
        verify(c.recovering)
        var view = findChild(c, "recoveryView")
        waitForRendering(view)
        var seen = []
        check(view, seen)
        verify(seen.indexOf(Strings.tr.recoveryTitle) >= 0, seen.join(" | "))
    }

    function test_power_menu_data() { return languages_data() }
    function test_power_menu(data) {
        Strings.lang = data.lang
        RayePalette.largerText = data.larger
        var bar = createTemporaryObject(barComponent, test)
        var menu = bar.powerFlyout
        menu.open()
        tryCompare(menu, "opened", true)
        var seen = []
        check(menu.contentItem, seen)
        verify(seen.indexOf(Strings.tr.updateAndShutDown) >= 0, seen.join(" | "))
        menu.close()
    }
}
