// "I forgot my PIN / password": the three security questions, then a new
// PIN or password, typed twice. It takes the place of the sign-in column's
// field; SignInColumn opens and closes it.
//
// In:  recovery     the SignInRecovery (see RecoveryService), never null
//                   while open
//      userName     the name shown on top; under it, always, the login
//                   name the service was given (two accounts may share a
//                   full name)
//      bottomInset  space taken at the bottom (the on-screen keyboard):
//                   the form scrolls so the focused field stays above it
// Out: closed()        Esc or Cancel
//      done(kind)      the service changed the PIN ("pin") or the
//                      password ("password"); nobody is signed in
//      edited()        something was typed (the screens' idle timers)
// Do:  open()   clear()   focusField()
//
// The PIN rules are checked here before anything is sent; the service
// checks them again. Answers and secrets live only in the fields until
// recover() is called: the fields are emptied as soon as it is (after
// wrong answers they are typed again), and when the view closes.
import QtQuick
import QtQuick.Controls.Basic as Basic
import QtQuick.Templates as T

FocusScope {
    id: view

    property QtObject recovery: null
    property string userName: ""
    property real bottomInset: 0

    // "pin" or "password"; a PIN only for someone who has one
    property string kind: "password"
    readonly property bool hasPin: recovery !== null && recovery.hasPin === true
    readonly property bool blocked: recovery !== null && recovery.blocked === true
    readonly property bool diskEncrypted: recovery !== null && recovery.diskEncrypted === true
    readonly property string login: recovery && recovery.user ? String(recovery.user) : ""
    readonly property string chosenKind: hasPin && kind === "pin" ? "pin" : "password"

    readonly property var questionIds: {
        var q = recovery ? recovery.questions : null
        if (!q || q.length !== 3)
            return []
        return [String(q[0]), String(q[1]), String(q[2])]
    }

    property bool opened: false
    // a request of this view is out, or its answer is on screen
    property bool sent: false
    // the login a request is out for: its answer is said only to them, even
    // if the view was closed meanwhile; another person on screen drops it
    property string pendingFor: ""
    property bool pending: false
    // a rule broken before sending ("answer-all", "length", "mismatch"...)
    property string localError: ""
    // the fields are being emptied by the view, not typed in
    property bool wiping: false

    // the wait before answers may be tried again
    property real deadline: 0
    property real now: Date.now()
    readonly property real remaining: deadline > now ? deadline - now : 0
    readonly property bool waiting: remaining > 0
    readonly property int waitMinutes: Math.max(1, Math.ceil(remaining / 60000))

    readonly property bool busy: recovery !== null && recovery.busy === true
    readonly property string serviceError: recovery && typeof recovery.error === "string" ? recovery.error : ""

    readonly property string errorText: {
        if (blocked)
            return Strings.tr.questionsClosed
        if (localError !== "")
            return words(localError)
        if (waiting)
            return waitMinutes === 1 ? Strings.tr.tooManyTriesOne : Strings.tr.tooManyTries.arg(waitMinutes)
        if (sent && !busy && serviceError !== "" && serviceError !== "wait")
            return words(serviceError)
        return ""
    }

    signal closed()

    // another person picked on the sign-in screen: their screen never shows
    // what was typed for the one before
    onLoginChanged: {
        pending = false
        if (opened) {
            clear()
            closed()
        }
    }
    signal done(string kind)
    signal edited()

    function words(code) {
        switch (code) {
        case "answers": return Strings.tr.wrongAnswers
        case "answer-all": return Strings.tr.answerAll
        case "length": return Strings.tr.pinLength
        case "digits": return Strings.tr.pinDigits
        case "simple": return Strings.tr.pinSimple
        case "password-rule": return Strings.tr.passwordRule
        case "empty-password": return Strings.tr.enterNewPassword
        case "mismatch": return chosenKind === "pin" ? Strings.tr.pinMismatch : Strings.tr.passwordMismatch
        default: return Strings.tr.recoveryUnavailable
        }
    }

    // "" when the PIN may be sent: 4 to 12 digits, not all the same digit,
    // not a run up or down (1234, 4321, 456789)
    function pinProblem(pin) {
        if (!/^[0-9]*$/.test(pin))
            return "digits"
        if (pin.length < 4 || pin.length > 12)
            return "length"
        var step = pin.charCodeAt(1) - pin.charCodeAt(0)
        if (step < -1 || step > 1)
            return ""
        for (var i = 2; i < pin.length; ++i)
            if (pin.charCodeAt(i) - pin.charCodeAt(i - 1) !== step)
                return ""
        return "simple"
    }

    function questionText(i) {
        var t = ""
        try {
            t = view.recovery ? String(view.recovery.questionText(view.questionIds[i]) || "") : ""
        } catch (e) {
            t = ""
        }
        return t !== "" ? t : Strings.tr.securityQuestion.arg(i + 1)
    }

    function answerField(i) {
        var row = questions.itemAt(i)
        return row ? row.field : null
    }

    function call(name) {
        try {
            if (view.recovery && typeof view.recovery[name] === "function")
                view.recovery[name]()
        } catch (e) {
        }
    }

    function open() {
        clear()
        kind = hasPin ? "pin" : "password"
        opened = true
        syncWait()
        call("refresh")
        focusField()
    }

    function clear() {
        opened = false
        sent = false
        localError = ""
        wipe()
        flick.contentY = 0
    }

    // empties every field without counting it as typing
    function wipe() {
        wiping = true
        for (var i = 0; i < 3; ++i) {
            var f = answerField(i)
            if (f)
                f.text = ""
        }
        newField.clear()
        confirmField.clear()
        wiping = false
    }

    function focusField() {
        if (view.activeFocus && view.Window.activeFocusItem !== view)
            return
        var f = answerField(0)
        if (f)
            f.focusField()
    }

    function syncWait() {
        var w = recovery ? Number(recovery.wait) : 0
        var t = Date.now()
        now = t
        deadline = w > 0 ? t + w * 1000 : 0
    }

    function typed() {
        if (wiping)
            return
        localError = ""
        if (!busy)
            sent = false
        edited()
    }

    function submit() {
        if (!opened || busy || waiting || blocked || !recovery)
            return
        localError = ""
        var answers = []
        for (var i = 0; i < 3; ++i) {
            var f = answerField(i)
            var a = f ? f.text : ""
            if (a.trim() === "") {
                localError = "answer-all"
                if (f)
                    f.focusField()
                return
            }
            answers.push(a)
        }
        var k = chosenKind
        var secret = newField.text
        var problem = k === "pin" ? pinProblem(secret) : (secret === "" ? "empty-password" : "")
        if (problem !== "") {
            localError = problem
            newField.focusField()
            return
        }
        if (confirmField.text !== secret) {
            confirmField.clear()
            localError = "mismatch"
            confirmField.focusField()
            return
        }
        sent = true
        pendingFor = login
        pending = true
        try {
            recovery.recover(answers, k, secret)
        } catch (e) {
            sent = false
            pending = false
            localError = "unavailable"
        }
        // nothing typed stays on screen once it went out
        answers = []
        secret = ""
        if (opened)
            wipe()
    }

    // after the service answered: the focus goes where the fix is
    function focusAfterAnswer() {
        if (!opened || !sent || busy)
            return
        var e = serviceError
        if (e === "answers") {
            var f = answerField(0)
            if (f)
                f.focusField()
        } else if (e === "length" || e === "digits" || e === "simple" || e === "password-rule") {
            newField.focusField()
        } else if (!view.activeFocus) {
            focusField()
        }
    }

    Keys.onEscapePressed: event => {
        event.accepted = true
        view.closed()
    }

    onWaitingChanged: {
        if (!waiting && opened)
            call("refresh")
    }

    Connections {
        target: view.recovery
        ignoreUnknownSignals: true
        function onWaitChanged() {
            view.syncWait()
        }
        function onErrorChanged() {
            view.focusAfterAnswer()
        }
        function onBusyChanged() {
            view.focusAfterAnswer()
        }
        function onRecovered(kind) {
            if (!view.pending || view.pendingFor !== view.login)
                return
            view.pending = false
            view.sent = false
            view.done(kind === "pin" ? "pin" : "password")
        }
    }

    Timer {
        interval: 1000
        repeat: true
        running: view.opened && view.waiting
        onTriggered: view.now = Date.now()
    }

    // the focused field stays on screen above the keyboard
    function ensureVisible(item) {
        var p = item.mapToItem(flick.contentItem, 0, 0)
        var top = p.y - 16
        var bottom = p.y + item.height + 16
        var y = flick.contentY
        if (top < y)
            y = top
        else if (bottom > y + flick.height)
            y = bottom - flick.height
        flick.contentY = Math.max(0, Math.min(y, flick.contentHeight - flick.height))
    }

    Connections {
        target: view.Window.window
        ignoreUnknownSignals: true
        function onActiveFocusItemChanged() {
            if (!view.opened)
                return
            var it = view.Window.activeFocusItem
            for (var p = it; p; p = p.parent)
                if (p === form) {
                    view.ensureVisible(it)
                    return
                }
        }
    }

    // --- pieces ----------------------------------------------------------
    // a plain text field, framed like the password field, never hidden
    component AnswerField: FocusScope {
        id: answer

        property alias text: input.text
        property string label: ""
        readonly property alias inputItem: input

        signal accepted()

        function focusField() {
            input.forceActiveFocus()
        }

        implicitWidth: 300
        implicitHeight: 36

        Rectangle {
            anchors.fill: parent
            radius: RayePalette.fieldRadius
            color: RayePalette.fieldFill
            border.width: RayePalette.highContrast && input.activeFocus ? RayePalette.focusWidth : 1
            border.color: RayePalette.highContrast && input.activeFocus ? RayePalette.focus
                                                                     : RayePalette.fieldBorder
            opacity: answer.enabled ? 1 : 0.6
        }

        Rectangle {
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: RayePalette.fieldRadius / 2
            anchors.rightMargin: RayePalette.fieldRadius / 2
            height: 2
            radius: 1
            color: RayePalette.accent
            opacity: input.activeFocus && !RayePalette.highContrast ? 1 : 0
            Behavior on opacity {
                NumberAnimation { duration: Motion.fast }
            }
        }

        Basic.TextField {
            id: input
            anchors.fill: parent
            leftPadding: 12
            rightPadding: 12
            topPadding: 0
            bottomPadding: 0
            verticalAlignment: TextInput.AlignVCenter
            background: null
            focus: true
            echoMode: TextInput.Normal
            inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase | Qt.ImhSensitiveData
            placeholderText: Strings.tr.answer
            placeholderTextColor: RayePalette.textSecondary
            color: RayePalette.text
            selectionColor: RayePalette.accent
            selectedTextColor: RayePalette.textOnAccent
            font.family: RayePalette.family
            font.pixelSize: Math.round(14 * RayePalette.textScale)
            selectByMouse: true
            Accessible.name: answer.label
            onAccepted: answer.accepted()
        }
    }

    // one of "Set a new PIN" / "Set a new password"
    component Choice: T.AbstractButton {
        id: choice

        implicitHeight: Math.round(36 * RayePalette.textScale)
        focusPolicy: Qt.StrongFocus
        hoverEnabled: true

        Accessible.role: Accessible.RadioButton
        Accessible.name: text
        Accessible.checked: checked

        Keys.onReturnPressed: clicked()
        Keys.onEnterPressed: clicked()

        contentItem: Row {
            spacing: 8
            leftPadding: 10
            rightPadding: 10

            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: 16
                height: 16
                radius: 8
                color: "transparent"
                border.width: 2
                border.color: choice.checked ? RayePalette.accent : RayePalette.textSecondary

                Rectangle {
                    anchors.centerIn: parent
                    width: 8
                    height: 8
                    radius: 4
                    color: RayePalette.accent
                    visible: choice.checked
                }
            }

            ShadowText {
                anchors.verticalCenter: parent.verticalCenter
                width: choice.width - 46
                elide: Text.ElideRight
                shadow: false
                text: choice.text
                font.pixelSize: Math.round(13 * RayePalette.textScale)
                opacity: choice.enabled ? 1 : 0.5
            }
        }

        background: Rectangle {
            radius: RayePalette.fieldRadius
            color: choice.checked ? RayePalette.selectedFill
                 : choice.hovered ? RayePalette.hoverFill : RayePalette.fieldFill
            border.width: choice.visualFocus ? RayePalette.focusWidth : 1
            border.color: choice.visualFocus ? RayePalette.focus
                        : choice.checked ? RayePalette.accent : RayePalette.fieldBorder
        }
    }

    // the accent button (send) and the plain one (Cancel)
    component ActionButton: T.AbstractButton {
        id: action

        property bool primary: false
        property bool working: false

        implicitHeight: Math.round(36 * RayePalette.textScale)
        focusPolicy: Qt.StrongFocus
        hoverEnabled: true

        Accessible.role: Accessible.Button
        Accessible.name: text

        Keys.onReturnPressed: clicked()
        Keys.onEnterPressed: clicked()

        contentItem: Item {
            ShadowText {
                anchors.centerIn: parent
                width: Math.min(implicitWidth, parent.width)
                elide: Text.ElideRight
                visible: !action.working
                shadow: false
                text: action.text
                color: action.primary ? RayePalette.textOnAccent : RayePalette.text
                font.pixelSize: Math.round(14 * RayePalette.textScale)
                font.weight: Font.DemiBold
                opacity: action.enabled ? 1 : 0.6
            }
            Spinner {
                objectName: action.primary ? "recoverySpinner" : ""
                anchors.centerIn: parent
                size: 18
                visible: action.working
            }
        }

        background: Rectangle {
            radius: RayePalette.fieldRadius
            color: action.primary
                   ? (!action.enabled && !action.working ? RayePalette.fieldFill
                      : action.pressed ? RayePalette.accentPressed
                      : action.hovered ? RayePalette.accentHover : RayePalette.accent)
                   : (action.pressed ? RayePalette.pressFill
                      : action.hovered ? RayePalette.hoverFill : RayePalette.fieldFill)
            border.width: action.visualFocus ? RayePalette.focusWidth : (action.primary ? 0 : 1)
            border.color: action.visualFocus ? RayePalette.focus : RayePalette.fieldBorder
        }
    }

    // --- the form --------------------------------------------------------
    Flickable {
        id: flick
        anchors.fill: parent
        anchors.bottomMargin: view.bottomInset
        contentWidth: width
        contentHeight: Math.max(height, form.height + 48)
        boundsBehavior: Flickable.StopAtBounds
        interactive: contentHeight > height
        clip: true

        Behavior on contentY {
            NumberAnimation { duration: Motion.normal; easing.type: Motion.enter }
        }

        Column {
            id: form
            width: Math.min(flick.width - 48, Math.round(340 * RayePalette.textScale))
            x: Math.round((flick.width - width) / 2)
            y: Math.max(24, Math.round((flick.height - height) / 2))

            ShadowText {
                objectName: "recoveryName"
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
                text: view.userName
                font.family: RayePalette.displayFamily
                font.weight: Font.DemiBold
                font.pixelSize: Math.round(24 * RayePalette.textScale)
                Accessible.role: Accessible.Heading
                Accessible.name: text
            }

            ShadowText {
                objectName: "recoveryLogin"
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideMiddle
                text: view.login
                font.pixelSize: Math.round(12 * RayePalette.textScale)
                color: RayePalette.textSecondary
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }

            Item { width: 1; height: 6 }

            ShadowText {
                objectName: "recoveryTitle"
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: Strings.tr.recoveryTitle
                font.pixelSize: Math.round(14 * RayePalette.textScale)
                color: RayePalette.textSecondary
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }

            // said before the start, not after
            Item { width: 1; height: diskNote.visible ? 10 : 0 }

            ShadowText {
                id: diskNote
                objectName: "diskNote"
                width: parent.width
                visible: view.diskEncrypted
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignHCenter
                text: Strings.tr.diskNote
                font.pixelSize: Math.round(13 * RayePalette.textScale)
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }

            Item { width: 1; height: 20 }

            Repeater {
                id: questions
                model: 3

                Column {
                    id: block
                    required property int index
                    readonly property alias field: field
                    width: form.width

                    ShadowText {
                        objectName: "question" + block.index
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: view.questionText(block.index)
                        font.pixelSize: Math.round(14 * RayePalette.textScale)
                        Accessible.role: Accessible.StaticText
                        Accessible.name: text
                    }

                    Item { width: 1; height: 6 }

                    AnswerField {
                        id: field
                        objectName: "answer" + block.index
                        width: parent.width
                        height: Math.round(36 * RayePalette.textScale)
                        label: view.questionText(block.index)
                        enabled: !view.busy
                        onTextChanged: view.typed()
                        onAccepted: view.submit()
                    }

                    Item { width: 1; height: 14 }
                }
            }

            Column {
                id: choices
                visible: view.hasPin
                spacing: 6

                Choice {
                    objectName: "pinChoice"
                    width: form.width
                    text: Strings.tr.newPinChoice
                    checked: view.chosenKind === "pin"
                    enabled: !view.busy
                    onClicked: {
                        view.kind = "pin"
                        view.typed()
                    }
                }
                Choice {
                    objectName: "passwordChoice"
                    width: form.width
                    text: Strings.tr.newPasswordChoice
                    checked: view.chosenKind === "password"
                    enabled: !view.busy
                    onClicked: {
                        view.kind = "password"
                        view.typed()
                    }
                }
            }

            Item { width: 1; height: choices.visible ? 14 : 0 }

            PasswordField {
                id: newField
                objectName: "newSecret"
                width: parent.width
                height: Math.round(36 * RayePalette.textScale)
                showSubmit: false
                busy: view.busy
                placeholder: view.chosenKind === "pin" ? Strings.tr.newPin : Strings.tr.newPassword
                onTextChanged: view.typed()
                onAccepted: view.submit()
            }

            Item { width: 1; height: 8 }

            PasswordField {
                id: confirmField
                objectName: "confirmSecret"
                width: parent.width
                height: Math.round(36 * RayePalette.textScale)
                showSubmit: false
                busy: view.busy
                placeholder: view.chosenKind === "pin" ? Strings.tr.confirmPin : Strings.tr.confirmPassword
                onTextChanged: view.typed()
                onAccepted: view.submit()
            }

            // a PIN pad on the on-screen keyboard, no word guessing
            Binding {
                target: newField.inputItem
                property: "inputMethodHints"
                value: Qt.ImhSensitiveData | Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
                       | Qt.ImhHiddenText | (view.chosenKind === "pin" ? Qt.ImhDigitsOnly : 0)
            }
            Binding {
                target: confirmField.inputItem
                property: "inputMethodHints"
                value: Qt.ImhSensitiveData | Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
                       | Qt.ImhHiddenText | (view.chosenKind === "pin" ? Qt.ImhDigitsOnly : 0)
            }

            Item { width: 1; height: walletNote.visible ? 12 : 0 }

            // said before a new password is set, not after
            ShadowText {
                id: walletNote
                objectName: "walletNote"
                width: parent.width
                visible: view.chosenKind === "password"
                wrapMode: Text.Wrap
                text: Strings.tr.walletNote
                font.pixelSize: Math.round(13 * RayePalette.textScale)
                color: RayePalette.textSecondary
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }

            Item { width: 1; height: 12 }

            // room for two lines, kept while empty: the form is centred, and a
            // line that comes and goes would move every box under the pointer
            Item {
                width: parent.width
                height: Math.max(Math.round(40 * RayePalette.textScale), errorLine.visible ? errorLine.implicitHeight : 0)

                ShadowText {
                    id: errorLine
                    objectName: "recoveryError"
                    width: parent.width
                    visible: view.errorText !== ""
                    text: view.errorText
                    wrapMode: Text.Wrap
                    horizontalAlignment: Text.AlignHCenter
                    font.pixelSize: Math.round(14 * RayePalette.textScale)
                    color: RayePalette.highContrast ? "#ffffff" : RayePalette.error
                    Accessible.role: Accessible.AlertMessage
                    Accessible.name: text
                }
            }

            Item { width: 1; height: 18 }

            Row {
                id: buttons
                spacing: 8

                ActionButton {
                    objectName: "recoverySubmit"
                    width: Math.floor((form.width - buttons.spacing) / 2)
                    primary: true
                    working: view.busy
                    enabled: !view.busy && !view.waiting && !view.blocked
                    text: Strings.tr.recoverySubmit
                    onClicked: view.submit()
                }
                ActionButton {
                    objectName: "recoveryCancel"
                    width: Math.floor((form.width - buttons.spacing) / 2)
                    text: Strings.tr.cancel
                    onClicked: view.closed()
                }
            }
        }
    }
}
