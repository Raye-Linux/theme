import QtQuick
import QtTest
import "../qml"

Item {
    id: root
    width: 500
    height: 500

    QtObject {
        id: fake
        property string version: "4.0"
        property var points: [{ title: "One", text: "First." }, { title: "Two", text: "Second." }, { title: "Three", text: "Third." }]
        property var shown: []
        property bool canSave: true
        property int nevers: 0
        signal openFailed()
        function show(point) { shown = shown.concat([point]) }
        function never() { ++nevers; return canSave }
    }

    Component { id: maker; NewsCard { backend: fake } }
    SignalSpy { id: done; signalName: "done" }

    TestCase {
        name: "Card"
        when: windowShown

        function make(properties) {
            fake.shown = []
            fake.canSave = true
            fake.nevers = 0
            const card = createTemporaryObject(maker, root, properties || {})
            verify(card)
            done.target = card
            done.clear()
            waitForRendering(card)
            return card
        }
        function press(card, name) {
            const button = findChild(card, name)
            verify(button && button.visible, name)
            mouseClick(button)
        }

        function test_not_now_only_closes() {
            const card = make()
            press(card, "laterButton")
            compare(done.count, 1)
            compare(fake.nevers, 0)
            compare(fake.shown, [])
        }

        function test_do_not_show_again_is_kept_or_said() {
            const card = make()
            fake.canSave = false
            press(card, "neverButton")
            compare(done.count, 0)
            verify(findChild(card, "problem").visible)
            fake.canSave = true
            waitForRendering(card)
            press(card, "neverButton")
            compare(done.count, 1)
            compare(fake.nevers, 2)
        }

        function test_show_me_goes_through_the_points() {
            const card = make()
            for (let i = 0; i < 3; ++i) {
                press(card, "showButton")
                compare(fake.shown[i], i)
                for (let j = 0; j < 3; ++j)
                    compare(findChild(card, "point" + j).visible, i === j)
                verify(!findChild(card, "neverButton").visible)
                waitForRendering(card)
            }
            compare(done.count, 0)
            press(card, "showButton")
            compare(done.count, 1)
            compare(fake.shown, [0, 1, 2])
        }

        function test_a_thing_that_does_not_open_is_said() {
            const card = make()
            press(card, "showButton")
            fake.openFailed()
            verify(findChild(card, "problem").visible)
            waitForRendering(card)
            press(card, "showButton")
            verify(!findChild(card, "problem").visible)
        }

        function test_it_leaves_by_itself_but_not_during_the_tour() {
            make({ leaveAfter: 100 })
            tryCompare(done, "count", 1, 2000)
            const card = make({ leaveAfter: 400 })
            press(card, "showButton")
            // nobody near it: only the tour keeps it
            mouseMove(root, root.width - 2, root.height - 2)
            root.forceActiveFocus()
            tryCompare(card, "inUse", false)
            wait(700)
            compare(done.count, 0)
        }

        function test_escape_closes() {
            const card = make()
            findChild(card, "laterButton").forceActiveFocus()
            keyClick(Qt.Key_Escape)
            compare(done.count, 1)
        }

        function test_long_words_stay_inside() {
            const card = make()
            for (const name of ["showButton", "laterButton", "neverButton"]) {
                const button = findChild(card, name)
                const at = button.mapToItem(card, 0, 0)
                verify(at.x >= 16 && at.x + button.width <= card.width - 16, name)
                verify(at.y + button.height <= card.height - 12, name)
            }
        }
    }
}
