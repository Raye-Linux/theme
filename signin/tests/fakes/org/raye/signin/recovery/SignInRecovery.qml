// A stand-in for raye-settings' SignInRecovery (C++): the same names, and
// a record of what the screens asked, so a test can play the service.
import QtQuick

QtObject {
    property string user: ""
    property bool available: true
    property bool hasPin: true
    property var questions: ["pet", "street", "teacher"]
    property bool noQuestions: false
    property string passwordHint: ""
    property int wait: 0
    property bool blocked: false
    property bool diskEncrypted: false
    property bool busy: false
    property string error: ""

    // answers at once, inside recover(), like a service that never waits
    property bool autoSucceed: false
    // false: busy is not set inside recover() (a service that says so later)
    property bool busyOnRecover: true

    property int refreshes: 0
    property var calls: []

    readonly property var texts: ({
        pet: "What was the name of your first pet?",
        street: "What street did you grow up on?",
        teacher: "Who was your favourite teacher?"
    })

    signal recovered(string kind)

    function questionText(id) {
        return texts[id] || ""
    }

    function refresh() {
        refreshes += 1
    }

    function recover(answers, kind, secret) {
        calls = calls.concat([{ answers: answers, kind: kind, secret: secret }])
        error = ""
        busy = busyOnRecover
        if (autoSucceed)
            succeed(kind)
    }

    // the test's side
    function answer(err) {
        busy = false
        error = err
    }

    function succeed(kind) {
        busy = false
        error = ""
        recovered(kind)
    }
}
