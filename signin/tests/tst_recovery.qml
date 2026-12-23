// "I forgot my PIN / password": the link under the field, the questions,
// the new PIN or password, and what the screens may never do (send
// without the rules, say which answer was wrong, sign in by themselves).
// The service is the stand-in of tests/fakes/org/raye/signin/recovery.
import QtQuick
import QtTest
import org.raye.signin
import org.raye.signin.recovery
import "Setup.js" as Setup

TestCase {
    id: test
    name: "Recovery"
    width: 800
    height: 600
    when: windowShown
    visible: true

    function initTestCase() {
        Setup.assets(RayePalette)
        Strings.lang = "en"
        Motion.reducedMotion = true
    }

    function cleanupTestCase() {
        Motion.reducedMotion = false
    }

    function cleanup() {
        Strings.lang = "en"
    }

    Component {
        id: fakeComponent
        SignInRecovery {}
    }

    Component {
        id: columnComponent
        SignInColumn {
            width: 800
            height: 600
            userName: "Alex Martin"
        }
    }

    Component {
        id: serviceComponent
        RecoveryService {}
    }

    SignalSpy { id: backSpy; signalName: "backRequested" }
    SignalSpy { id: submittedSpy; signalName: "submitted" }

    property var fake: null

    function make(fakeProps) {
        fake = createTemporaryObject(fakeComponent, test, fakeProps || {})
        var c = createTemporaryObject(columnComponent, test, { recovery: fake })
        verify(c)
        backSpy.target = c
        backSpy.clear()
        submittedSpy.target = c
        submittedSpy.clear()
        c.focusField()
        return c
    }

    function part(c, name) {
        var o = findChild(c, name)
        verify(o, name)
        return o
    }

    function open(c) {
        var link = part(c, "forgotLink")
        verify(link.visible, "the link shows")
        waitForRendering(c)
        mouseClick(link)
        verify(c.recovering)
        return part(c, "recoveryView")
    }

    function fill(c, secret, confirm) {
        part(c, "answer0").text = "Rex"
        part(c, "answer1").text = "Elm Street"
        part(c, "answer2").text = "Mrs Brown"
        part(c, "newSecret").text = secret
        part(c, "confirmSecret").text = confirm === undefined ? secret : confirm
    }

    function send(c) {
        part(c, "confirmSecret").focusField()
        keyClick(Qt.Key_Return)
    }

    function errorText(c) {
        var e = part(c, "recoveryError")
        return e.visible ? e.text : ""
    }

    // --- the link ------------------------------------------------------

    function test_no_service_no_link() {
        var c = createTemporaryObject(columnComponent, test)
        verify(!part(c, "forgotLink").visible, "no service: no link")
        c.openRecovery()
        verify(!c.recovering, "and no way in")
        compare(c.passwordField.placeholder, "Password")
    }

    function test_missing_module_loads_nothing() {
        var s = createTemporaryObject(serviceComponent, test,
                                      { source: Qt.resolvedUrl("MissingRecovery.qml") })
        tryVerify(function () { return s.status === Loader.Error })
        compare(s.backend, null)
        var c = createTemporaryObject(columnComponent, test, { recovery: s.backend })
        verify(!part(c, "forgotLink").visible)
        // signing in still works
        submittedSpy.target = c
        submittedSpy.clear()
        c.passwordField.focusField()
        keyClick(Qt.Key_A)
        keyClick(Qt.Key_Return)
        compare(submittedSpy.count, 1)
        compare(submittedSpy.signalArguments[0][0], "a")
    }

    function test_module_present_loads_the_service() {
        var s = createTemporaryObject(serviceComponent, test)
        tryVerify(function () { return s.backend !== null })
        verify(s.backend.questionText("pet") !== "", "the module's SignInRecovery is made")
        s.active = false
        compare(s.backend, null)
    }

    function test_link_needs_three_questions_data() {
        return [
            { tag: "not available", props: { available: false } },
            { tag: "no questions", props: { questions: [] } },
            { tag: "two questions", props: { questions: ["pet", "street"] } },
            { tag: "questions not a list", props: { questions: undefined } }
        ]
    }

    function test_link_needs_three_questions(data) {
        var c = make(data.props)
        verify(!part(c, "forgotLink").visible, data.tag)
        c.openRecovery()
        verify(!c.recovering)
    }

    // as raye-settings' SignInRecovery answers when nothing is saved:
    // not available, and noQuestions
    function test_no_questions_says_why() {
        var c = make({ available: false, questions: [], noQuestions: true })
        verify(!part(c, "noQuestionsLine").visible, "nothing before a wrong password")
        c.fail("")
        verify(part(c, "noQuestionsLine").visible, "why there is no link, and where to look")
        c.reset()
        verify(!part(c, "noQuestionsLine").visible)
        // questions saved, or a service that does not answer: no such line
        var d = make()
        d.fail("")
        verify(!part(d, "noQuestionsLine").visible)
        var e = make({ available: false, questions: [] })
        e.fail("")
        verify(!part(e, "noQuestionsLine").visible)
    }

    function test_hint_after_a_wrong_password() {
        var c = make({ passwordHint: "the <b>dog</b>" })
        verify(!part(c, "hintLine").visible, "nothing before a wrong password")
        c.fail("")
        verify(part(c, "hintLine").visible)
        compare(part(c, "hintLine").text, "Password hint: the <b>dog</b>")
        compare(part(c, "hintLine").textFormat, Text.PlainText)
        c.reset()
        verify(!part(c, "hintLine").visible)
        var d = make()
        d.fail("")
        verify(!part(d, "hintLine").visible, "no hint saved")
    }

    function test_link_hidden_without_field() {
        var c = make()
        verify(part(c, "forgotLink").visible)
        c.needsPassword = false
        verify(!part(c, "forgotLink").visible, "an account without a password")
        c.needsPassword = true
        c.busy = true
        verify(!part(c, "forgotLink").visible, "a sign-in under way")
    }

    function test_link_words() {
        var c = make({ hasPin: true })
        compare(part(c, "forgotLink").text, "I forgot my PIN")
        compare(c.passwordField.placeholder, "PIN or password")
        fake.hasPin = false
        compare(part(c, "forgotLink").text, "I forgot my password")
        compare(c.passwordField.placeholder, "Password")
        Strings.lang = "fr"
        compare(part(c, "forgotLink").text, "J'ai oublié mon mot de passe")
        fake.hasPin = true
        compare(part(c, "forgotLink").text, "J'ai oublié mon NIP")
        compare(c.passwordField.placeholder, "NIP ou mot de passe")
    }

    // --- the view ------------------------------------------------------

    function test_opens_with_the_questions() {
        var c = make()
        var refreshes = fake.refreshes
        var v = open(c)
        verify(v.visible)
        verify(!c.passwordField.visible, "the sign-in field gives way")
        verify(fake.refreshes > refreshes, "the service is asked again")
        compare(part(c, "question0").text, "What was the name of your first pet?")
        compare(part(c, "question2").text, "Who was your favourite teacher?")
        var a = part(c, "answer0")
        verify(a.inputItem.activeFocus, "the first answer has the focus")
        compare(a.inputItem.echoMode, TextInput.Normal, "answers are not hidden")
        verify(a.inputItem.inputMethodHints & Qt.ImhNoPredictiveText, "no autocorrect")
        compare(a.inputItem.Accessible.name, "What was the name of your first pet?")
        // what the password fields are called (Qt reads a password edit's
        // Accessible.name as empty from QML, so the placeholder is checked)
        compare(part(c, "newSecret").placeholder, "New PIN")
        compare(part(c, "confirmSecret").placeholder, "Confirm PIN")
    }

    function test_tab_order() {
        var c = make()
        open(c)
        keyClick(Qt.Key_R)
        keyClick(Qt.Key_Tab)
        verify(part(c, "answer1").inputItem.activeFocus)
        keyClick(Qt.Key_Tab)
        verify(part(c, "answer2").inputItem.activeFocus)
        keyClick(Qt.Key_Tab)
        verify(part(c, "pinChoice").activeFocus)
        keyClick(Qt.Key_Tab)
        verify(part(c, "passwordChoice").activeFocus)
        keyClick(Qt.Key_Tab)
        verify(part(c, "newSecret").inputItem.activeFocus)
        keyClick(Qt.Key_Tab)
        verify(part(c, "confirmSecret").inputItem.activeFocus)
        keyClick(Qt.Key_Tab)
        verify(part(c, "recoverySubmit").activeFocus)
        keyClick(Qt.Key_Tab)
        verify(part(c, "recoveryCancel").activeFocus)
    }

    function test_sends_three_answers_kind_and_secret() {
        var c = make()
        open(c)
        fill(c, "2580")
        send(c)
        compare(fake.calls.length, 1)
        var call = fake.calls[0]
        compare(call.answers.length, 3)
        compare(call.answers[0], "Rex")
        compare(call.answers[1], "Elm Street")
        compare(call.answers[2], "Mrs Brown")
        compare(call.kind, "pin")
        compare(call.secret, "2580")
        compare(submittedSpy.count, 0, "nothing signs in")
        // nothing typed stays in the screen once the request is out
        for (var i = 0; i < 3; ++i)
            compare(part(c, "answer" + i).text, "", "answer " + i)
        compare(part(c, "newSecret").text, "")
        compare(part(c, "confirmSecret").text, "")
    }

    function test_submit_button_sends() {
        var c = make({ hasPin: false })
        open(c)
        fill(c, "correct horse battery")
        waitForRendering(c)
        mouseClick(part(c, "recoverySubmit"))
        compare(fake.calls.length, 1)
        compare(fake.calls[0].kind, "password")
        compare(fake.calls[0].secret, "correct horse battery")
    }

    function test_pin_rules_block_sending_data() {
        return [
            { tag: "too short", pin: "258", text: "A PIN has 4 to 12 digits." },
            { tag: "too long", pin: "2580258025802", text: "A PIN has 4 to 12 digits." },
            { tag: "letters", pin: "25a0", text: "A PIN can only have digits." },
            { tag: "1111", pin: "1111", text: "That PIN is too easy to guess. Avoid repeated or sequential digits." },
            { tag: "1234", pin: "1234", text: "That PIN is too easy to guess. Avoid repeated or sequential digits." },
            { tag: "4321", pin: "4321", text: "That PIN is too easy to guess. Avoid repeated or sequential digits." },
            { tag: "456789", pin: "456789", text: "That PIN is too easy to guess. Avoid repeated or sequential digits." },
            { tag: "000000", pin: "000000", text: "That PIN is too easy to guess. Avoid repeated or sequential digits." }
        ]
    }

    function test_pin_rules_block_sending(data) {
        var c = make()
        open(c)
        fill(c, data.pin)
        send(c)
        compare(fake.calls.length, 0, "nothing goes out")
        compare(errorText(c), data.text)
    }

    function test_pin_rules_let_good_pins_through_data() {
        return ["2580", "1357", "1123", "907312", "193456789012"].map(
            function (p) { return { tag: p, pin: p } })
    }

    function test_pin_rules_let_good_pins_through(data) {
        var c = make()
        open(c)
        fill(c, data.pin)
        send(c)
        compare(fake.calls.length, 1, data.pin)
    }

    function test_confirmation_must_match() {
        var c = make()
        open(c)
        fill(c, "2580", "2581")
        send(c)
        compare(fake.calls.length, 0)
        compare(errorText(c), "The PINs don't match.")
        c.recoveryView.kind = "password"
        fill(c, "long password", "long passwore")
        send(c)
        compare(fake.calls.length, 0)
        compare(errorText(c), "The passwords don't match.")
    }

    function test_every_answer_needed() {
        var c = make()
        open(c)
        fill(c, "2580")
        part(c, "answer1").text = "   "
        send(c)
        compare(fake.calls.length, 0)
        compare(errorText(c), "Answer all three questions.")
        verify(part(c, "answer1").inputItem.activeFocus, "the focus goes to the empty answer")
    }

    function test_empty_password_blocked() {
        var c = make({ hasPin: false })
        open(c)
        fill(c, "")
        send(c)
        compare(fake.calls.length, 0)
        compare(errorText(c), "Enter a new password.")
    }

    function test_wrong_answers_never_name_a_question() {
        var c = make()
        open(c)
        fill(c, "2580")
        send(c)
        fake.answer("answers")
        var text = errorText(c)
        compare(text, "Those answers don't match. Check them and try again.")
        for (var i = 0; i < fake.questions.length; ++i)
            verify(text.indexOf(fake.questionText(fake.questions[i])) < 0)
        verify(!/[0-9]|first|second|third|Rex|Elm|Brown/i.test(text), "no number, no answer: " + text)
        compare(part(c, "answer0").text, "", "the answers were not kept: typed again")
        verify(part(c, "answer0").inputItem.activeFocus)
        Strings.lang = "fr"
        compare(errorText(c), "Ces réponses ne correspondent pas. Vérifiez-les et réessayez.")
    }

    function test_service_errors_in_plain_words_data() {
        return [
            { tag: "length", text: "A PIN has 4 to 12 digits." },
            { tag: "digits", text: "A PIN can only have digits." },
            { tag: "simple", text: "That PIN is too easy to guess. Avoid repeated or sequential digits." },
            { tag: "password-rule", text: "That password isn't allowed. Try a longer one that's harder to guess." },
            { tag: "unavailable", text: "This isn't available right now. Try again later." },
            { tag: "something new", text: "This isn't available right now. Try again later." }
        ]
    }

    function test_service_errors_in_plain_words(data) {
        var c = make()
        open(c)
        fill(c, "2580")
        send(c)
        fake.answer(data.tag)
        compare(errorText(c), data.text)
        // typing clears it, like the sign-in field's error
        part(c, "answer0").focusField()
        keyClick(Qt.Key_S)
        compare(errorText(c), "")
    }

    function test_old_error_not_shown_on_open() {
        var c = make({ error: "answers" })
        open(c)
        compare(errorText(c), "", "an error from before this view is not this view's")
    }

    function test_wait_counts_down_and_blocks() {
        var c = make()
        var v = open(c)
        fill(c, "2580")
        fake.wait = 300
        compare(errorText(c), "Too many tries. Try again in 5 minutes.")
        var submit = part(c, "recoverySubmit")
        verify(!submit.enabled, "no try while waiting")
        send(c)
        compare(fake.calls.length, 0)
        v.now = v.deadline - 61000
        compare(errorText(c), "Too many tries. Try again in 2 minutes.")
        v.now = v.deadline - 30000
        compare(errorText(c), "Too many tries. Try again in 1 minute.")
        Strings.lang = "fr"
        compare(errorText(c), "Trop d'essais. Réessayez dans 1 minute.")
        v.now = v.deadline - 125000
        compare(errorText(c), "Trop d'essais. Réessayez dans 3 minutes.")
        Strings.lang = "en"
        var refreshes = fake.refreshes
        v.now = v.deadline
        verify(submit.enabled, "the wait is over")
        compare(errorText(c), "")
        tryVerify(function () { return fake.refreshes > refreshes }, 3000, "the service is asked again")
        send(c)
        compare(fake.calls.length, 1)
    }

    function test_wait_already_running_when_opened() {
        var c = make({ wait: 90 })
        open(c)
        compare(errorText(c), "Too many tries. Try again in 2 minutes.")
        verify(!part(c, "recoverySubmit").enabled)
    }

    function test_busy() {
        var c = make()
        open(c)
        fill(c, "2580")
        send(c)
        verify(fake.busy)
        verify(part(c, "recoverySpinner").visible)
        verify(!part(c, "recoverySubmit").enabled)
        verify(!part(c, "answer0").enabled)
        send(c)
        compare(fake.calls.length, 1, "one request at a time")
    }

    function test_choice_and_wallet_note() {
        var c = make({ hasPin: true })
        open(c)
        verify(part(c, "pinChoice").visible)
        verify(part(c, "passwordChoice").visible)
        compare(c.recoveryView.kind, "pin", "they forgot their PIN")
        verify(!part(c, "walletNote").visible, "no wallet note for a PIN")
        verify(part(c, "newSecret").inputItem.inputMethodHints & Qt.ImhDigitsOnly, "digits keyboard")
        waitForRendering(c)
        mouseClick(part(c, "passwordChoice"))
        compare(c.recoveryView.kind, "password")
        var note = part(c, "walletNote")
        verify(note.visible, "the wallet note shows before anything is sent")
        compare(note.text, "Your saved passwords in KDE Wallet stay locked with your old password. "
                + "If you don't remember it, the passwords saved there cannot be opened.")
        compare(fake.calls.length, 0)
        compare(part(c, "newSecret").placeholder, "New password")
        compare(part(c, "confirmSecret").placeholder, "Confirm password")
        verify(!(part(c, "newSecret").inputItem.inputMethodHints & Qt.ImhDigitsOnly))
    }

    function test_no_pin_no_pin_choice() {
        var c = make({ hasPin: false })
        open(c)
        verify(!part(c, "pinChoice").visible, "a PIN is only offered to who had one")
        compare(c.recoveryView.kind, "password")
        verify(part(c, "walletNote").visible)
        c.recoveryView.kind = "pin"
        fill(c, "2580")
        send(c)
        compare(fake.calls.length, 1)
        compare(fake.calls[0].kind, "password", "never a PIN for someone without one")
    }

    function test_success_returns_to_the_field_data() {
        return [
            { tag: "pin", hasPin: true, secret: "2580", text: "Your PIN has been changed. Sign in with it." },
            { tag: "password", hasPin: false, secret: "a new one", text: "Your password has been changed. Sign in with it." }
        ]
    }

    function test_success_returns_to_the_field(data) {
        var c = make({ hasPin: data.hasPin })
        open(c)
        fill(c, data.secret)
        send(c)
        fake.succeed(data.tag)
        verify(!c.recovering)
        verify(c.passwordField.visible)
        verify(c.passwordField.inputItem.activeFocus, "back in the field")
        compare(c.passwordField.text, "", "nothing typed for them")
        compare(submittedSpy.count, 0, "nothing signs in by itself")
        var line = part(c, "messageLine")
        verify(line.visible)
        compare(line.text, data.text)
        compare(part(c, "newSecret").text, "", "the new secret is not kept")
        compare(part(c, "answer0").text, "", "nor the answers")
    }

    function test_another_user_closes_and_clears_the_questions() {
        var c = make({ hasPin: true, user: "alex" })
        open(c)
        fill(c, "2580")
        send(c)
        fake.user = "sam"
        verify(!c.recovering, "the questions of the other person close")
        compare(part(c, "answer0").text, "", "nothing typed stays on screen")
        fake.succeed("pin")
        compare(part(c, "messageLine").text === "Your PIN has been changed. Sign in with it." && part(c, "messageLine").visible, false,
                "the old person's result is not shown for the new one")
    }

    function test_a_result_after_the_view_closed_is_still_said() {
        var c = make({ hasPin: true, user: "alex" })
        open(c)
        fill(c, "2580")
        send(c)
        c.reset()
        verify(!c.recovering)
        fake.succeed("pin")
        var line = part(c, "messageLine")
        verify(line.visible, "the person learns their PIN changed")
        compare(line.text, "Your PIN has been changed. Sign in with it.")
        compare(submittedSpy.count, 0, "nothing signs in by itself")
    }

    function test_success_words_in_french() {
        Strings.lang = "fr"
        var c = make()
        open(c)
        fill(c, "2580")
        send(c)
        fake.succeed("pin")
        compare(part(c, "messageLine").text, "Votre NIP a été changé. Connectez-vous avec celui-ci.")
    }

    function test_escape_goes_back() {
        var c = make()
        open(c)
        fill(c, "2580")
        keyClick(Qt.Key_Escape)
        verify(!c.recovering)
        compare(backSpy.count, 0, "Escape leaves the questions, not the sign-in")
        verify(c.passwordField.inputItem.activeFocus)
        open(c)
        compare(part(c, "answer0").text, "", "what was typed is gone")
        compare(part(c, "newSecret").text, "")
        keyClick(Qt.Key_Escape)
        keyClick(Qt.Key_Escape)
        compare(backSpy.count, 1, "the second Escape is the sign-in's own")
    }

    function test_cancel_goes_back() {
        var c = make()
        open(c)
        waitForRendering(c)
        mouseClick(part(c, "recoveryCancel"))
        verify(!c.recovering)
        verify(c.passwordField.inputItem.activeFocus)
        compare(fake.calls.length, 0)
    }

    // Escape does not undo a request already sent: when the service then
    // says the PIN changed, the person is told (else they would keep typing
    // the old one). Nothing signs in by itself either way.
    function test_late_answer_after_cancel_is_still_said() {
        var c = make()
        open(c)
        fill(c, "2580")
        send(c)
        keyClick(Qt.Key_Escape)
        fake.succeed("pin")
        compare(part(c, "messageLine").visible, true, "the change that happened is said")
        compare(submittedSpy.count, 0)
    }

    function test_reset_closes_it() {
        var c = make()
        open(c)
        fill(c, "2580")
        c.reset()
        verify(!c.recovering)
        compare(part(c, "answer0").text, "")
        compare(part(c, "confirmSecret").text, "")
    }

    function test_focus_stays_in_the_questions() {
        var c = make()
        open(c)
        part(c, "answer2").focusField()
        c.focusField()
        verify(part(c, "answer2").inputItem.activeFocus, "the on-screen keyboard keeps typing where it was")
        c.typeText("x")
        compare(c.passwordField.text, "", "nothing lands in the hidden field")
    }

    function test_edits_are_activity() {
        var c = make()
        var count = 0
        c.recoveryEdited.connect(function () { count += 1 })
        open(c)
        keyClick(Qt.Key_R)
        verify(count > 0, "the screens keep the view up while answers are typed")
    }

    function test_service_gone_closes_it() {
        var c = make()
        open(c)
        fake.available = false
        verify(!c.recovering)
        verify(c.passwordField.visible)
    }

    // the line about wrong answers goes at the first letter: no box moves
    function test_the_error_line_does_not_move_the_boxes() {
        var c = make()
        open(c)
        var box = part(c, "answer0")
        fill(c, "2580")
        send(c)
        fake.answer("answers")
        verify(errorText(c) !== "")
        waitForRendering(c)
        var before = box.mapToItem(c, 0, 0).y
        box.text = "R"
        compare(errorText(c), "")
        waitForRendering(c)
        compare(box.mapToItem(c, 0, 0).y, before)
    }

    // a "failure" PAM said before the reset must not read as the reset failing
    function test_an_old_message_never_covers_the_success_words() {
        var c = make({ hasPin: false })
        c.message = "Authentication failure"
        open(c)
        fill(c, "a new one")
        send(c)
        fake.succeed("password")
        var line = part(c, "messageLine")
        verify(line.visible)
        compare(line.text, "Your password has been changed. Sign in with it.")
        c.passwordField.text = "a new one"
        c.submitted("a new one")
        compare(line.text, "Authentication failure", "what comes after the next try is shown")
    }

    function test_closed_questions_are_said_before_typing() {
        var c = make({ blocked: true })
        open(c)
        verify(errorText(c).indexOf("closed") > 0, errorText(c))
        verify(!part(c, "recoverySubmit").enabled)
    }

    function test_an_encrypted_disk_is_said_before_the_start() {
        var c = make({ diskEncrypted: true, hasPin: false })
        open(c)
        var note = part(c, "diskNote")
        verify(note.visible)
        compare(note.text, "This PC's disk is encrypted. This does not change the disk password.")
        verify(note.mapToItem(c, 0, 0).y < part(c, "answer0").mapToItem(c, 0, 0).y, "said before the questions")
        var plain = make()
        open(plain)
        verify(!part(plain, "diskNote").visible)
    }

    function test_strings_in_both_languages() {
        var keys = ["forgotPin", "forgotPassword", "pinOrPassword", "recoveryTitle", "answer",
                    "securityQuestion", "newPinChoice", "newPasswordChoice", "newPin", "confirmPin",
                    "newPassword", "confirmPassword", "recoverySubmit", "wrongAnswers", "tooManyTries",
                    "tooManyTriesOne", "walletNote", "pinChanged", "passwordChanged", "answerAll",
                    "pinLength", "pinDigits", "pinSimple", "passwordRule", "enterNewPassword",
                    "pinMismatch", "passwordMismatch", "recoveryUnavailable", "questionsClosed", "diskNote"]
        for (var i = 0; i < keys.length; ++i) {
            verify(typeof Strings.en[keys[i]] === "string" && Strings.en[keys[i]] !== "", "en." + keys[i])
            verify(typeof Strings.fr[keys[i]] === "string" && Strings.fr[keys[i]] !== "", "fr." + keys[i])
            verify(Strings.fr[keys[i]] !== Strings.en[keys[i]], "fr." + keys[i] + " is French")
        }
    }

    // a service that says it is busy a little later: emptying the fields
    // after sending is not the user typing, the answer still shows
    function test_answer_shows_after_the_fields_were_emptied() {
        var c = make({ busyOnRecover: false })
        open(c)
        fill(c, "2580")
        send(c)
        compare(part(c, "answer0").text, "")
        fake.answer("answers")
        compare(errorText(c), "Those answers don't match. Check them and try again.")
    }

    // two accounts may share a full name: the login name says whose
    // PIN or password is about to change
    function test_login_name_under_the_name() {
        var c = make({ user: "alex" })
        open(c)
        var login = part(c, "recoveryLogin")
        verify(login.visible)
        compare(login.text, "alex")
        compare(part(c, "recoveryName").text, "Alex Martin")
        verify(login.font.pixelSize < part(c, "recoveryName").font.pixelSize, "small text")
        var n = part(c, "recoveryName").mapToItem(c, 0, 0)
        var l = login.mapToItem(c, 0, 0)
        verify(l.y > n.y, "under the name")
    }
}
