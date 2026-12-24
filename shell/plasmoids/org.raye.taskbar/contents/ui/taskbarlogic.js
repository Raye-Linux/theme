// The taskbar's decisions, as plain functions so they can be tested
// without Plasma: pinned apps as launcher URLs, how the buttons fit
// (labels, small buttons, the "..." overflow), what a click does, the
// indicator under a button and the badge text.
.pragma library

var pitch = 44              // one 40 px button to the next
var smallPitch = 36         // "Show smaller taskbar buttons": 32 px buttons
var labelMin = 160          // a button with its window title
var labelMax = 200
var labelGap = 4            // between two labelled buttons
var overflowPitch = 44      // the "..." button
var pitch10 = 48            // the Windows 10 look: 48 px buttons that touch
var pitch7 = 62             // the Windows 7 look: 60 px glass buttons, 2 px apart
var barHeights = [48, 40]   // what the looks use when no height was chosen

// --- pinned apps -------------------------------------------------------

// Same check as ShellSettings::isDesktopId: a file name, never a path.
function isDesktopId(id) {
    return typeof id === "string" && /^[A-Za-z0-9][A-Za-z0-9._+-]*\.desktop$/.test(id) && id.length <= 255
}

// "org.kde.dolphin.desktop" -> "applications:org.kde.dolphin.desktop",
// the form Plasma's tasks model keeps launchers in. "" when not an id.
function launcherForDesktopId(id) {
    return isDesktopId(id) ? "applications:" + id : ""
}

// The desktop id back from a launcher URL: "applications:x.desktop",
// "file:///usr/share/applications/x.desktop" or a plain path. "" when
// the launcher is not a desktop file (an executable, a web URL).
function desktopIdForLauncher(url) {
    var s = String(url || "")
    var q = s.indexOf("?")
    if (q >= 0)
        s = s.substring(0, q)   // Plasma adds ?iconData=... to some
    if (s.indexOf("applications:") === 0)
        s = s.substring("applications:".length)
    else if (s.indexOf("file://") === 0 || s.indexOf("/") === 0)
        s = s.substring(s.lastIndexOf("/") + 1)
    else if (s.indexOf(":") >= 0)
        return ""
    s = decodeURIComponent(s)
    return isDesktopId(s) ? s : ""
}

function launchersForPinned(ids) {
    var out = []
    for (var i = 0; i < ids.length; ++i) {
        var url = launcherForDesktopId(ids[i])
        if (url !== "" && out.indexOf(url) < 0)
            out.push(url)
    }
    return out
}

function pinnedForLaunchers(urls) {
    var out = []
    for (var i = 0; i < urls.length; ++i) {
        var id = desktopIdForLauncher(urls[i])
        if (id !== "" && out.indexOf(id) < 0)
            out.push(id)
    }
    return out
}

// The pins whose app is not there: Plasma draws them as a blank icon.
// One pinned from a file elsewhere (a file: launcher) has its icon.
function missingPins(ids, installed, launchers) {
    const fromFiles = launchers.filter(url => String(url).indexOf("applications:") !== 0).map(desktopIdForLauncher)
    return ids.filter(id => !installed(id) && fromFiles.indexOf(id) < 0)
}

// The apps pinned once the row's launchers are `shown`: the saved ones still
// there or left out of the row (`missing`), then the new ones. Not asked again
// here: an app installed a moment ago is not in the row yet.
function pinsAfter(shown, saved, missing) {
    return saved.filter(id => shown.indexOf(id) >= 0 || missing.indexOf(id) >= 0)
                .concat(shown.filter(id => saved.indexOf(id) < 0))
}

function sameList(a, b) {
    if (a.length !== b.length)
        return false
    for (var i = 0; i < a.length; ++i) {
        if (a[i] !== b[i])
            return false
    }
    return true
}

// --- fitting the buttons -----------------------------------------------

// How the buttons are drawn in the room the taskbar has.
//   combine:      "always", "full" (only when the taskbar is full), "never"
//   smallButtons: "never", "always", "full"
//   grouped:      buttons when windows of an app share one button
//   ungrouped:    buttons when each window has its own
//   available:    width in px
// Returns { labels, small, count, buttonWidth, pitch, visible, overflow,
//           width } where count is the number of buttons drawn (grouped
// or not), visible how many fit before the "..." and width what the
// row takes.
//   windows10:    buttons side by side, pitch10 wide
//   windows7:     glass buttons, pitch7 wide
//   closed:       one true per pinned app with no window, in the order of
//                 the row: beside names it keeps to its icon. `steps` then
//                 has the way from each button to the next (else null)
function fit(combine, smallButtons, grouped, ungrouped, available, windows10, windows7, closed) {
    var normal = windows10 ? pitch10 : windows7 ? pitch7 : pitch
    available = Math.max(0, Math.floor(available))
    var iconsOnly = closed ? closed.filter(c => c).length : 0
    var iconStep = smallButtons === "always" ? smallPitch : normal
    var labels = false
    if (combine === "never")
        labels = true
    else if (combine === "full")
        labels = iconsOnly * iconStep + (ungrouped - iconsOnly) * (labelMin + labelGap) <= available
    var count = labels ? ungrouped : grouped

    var small = smallButtons === "always"
    if (!small && smallButtons === "full" && !labels)
        small = count * normal > available

    var buttonWidth, step
    if (labels) {
        // as wide as the room allows, between the two sizes
        var named = count - iconsOnly
        var each = named > 0 ? Math.floor((available - iconsOnly * iconStep) / named) - labelGap : labelMax
        buttonWidth = Math.max(labelMin, Math.min(labelMax, each))
        step = buttonWidth + labelGap
    } else {
        step = small ? smallPitch : normal
        buttonWidth = step - (windows7 ? 2 : 4)
    }

    var visible = count
    var overflow = false
    if (labels && iconsOnly > 0) {
        var steps = []
        for (var i = 0; i < count; ++i)
            steps.push(closed[i] ? iconStep : step)
        overflow = startOf(count, steps, step) > available
        while (overflow && visible > 0 && startOf(visible, steps, step) > available - overflowPitch)
            --visible
        return {
            labels: true, small: small, count: count, buttonWidth: buttonWidth, pitch: step,
            visible: visible, overflow: overflow, steps: steps,
            width: startOf(visible, steps, step) + (overflow ? overflowPitch : 0)
        }
    }
    if (count * step > available) {
        overflow = true
        visible = Math.max(0, Math.floor((available - overflowPitch) / step))
    }
    var width = visible * step + (overflow ? overflowPitch : 0)
    return {
        labels: labels, small: small, count: count, buttonWidth: buttonWidth,
        pitch: step, visible: visible, overflow: overflow, width: width, steps: null
    }
}

// Where button i starts in the row
function startOf(i, steps, pitch) {
    if (!steps)
        return i * pitch
    var x = 0
    for (var j = 0; j < i; ++j)
        x += j < steps.length ? steps[j] : pitch
    return x
}

// The steps in the order shown while the button `from` is held over `to`
function shownSteps(steps, from, to) {
    if (!steps || from < 0 || to < 0 || from === to)
        return steps
    var shown = steps.slice()
    shown.splice(to, 0, shown.splice(from, 1)[0])
    return shown
}

// The thickness Plasma's panel should have, or 0 to leave it alone.
//   now:       what it is
//   wanted:    ShellSettings.barHeight
//   switched:  the look was just changed (else: the session starts)
// At the start only a panel still as thick as the Windows 11 look's goes
// to the Windows 10 one's; a panel made thicker or thinner in Plasma's own
// edit mode is the user's and stays.
//   given:     the height followed until now: a panel that has it goes on
//              following, to any height (undo, reset, another saved look)
function panelThickness(now, wanted, switched, given) {
    if (switched && now === given && wanted !== now)
        return wanted
    if (now === wanted || barHeights.indexOf(now) < 0 || barHeights.indexOf(wanted) < 0)
        return 0
    return switched || wanted < now ? wanted : 0
}

// The panel's applets in the order the person chose. An applet that is not
// one of Raye's (added in Plasma's own edit mode) keeps its place.
//   ids:    the applets as they stand
//   kinds:  { id: plugin name }
//   order:  ShellSettings.taskbarOrder
var plugins = {
    start: "org.raye.start",
    apps: "org.raye.taskbar",
    tray: "org.kde.plasma.systemtray",
    quick: "org.raye.quicksettings",
    clock: "org.raye.clock"
}
function appletOrder(ids, kinds, order) {
    const known = Object.values(plugins)
    const sorted = []
    for (const item of order)
        sorted.push(...ids.filter(id => kinds[id] === plugins[item]))
    return ids.map(id => known.indexOf(kinds[id]) >= 0 ? sorted.shift() : id)
}

// Start stands right before the apps: it then centres the whole group
function startBeside(order) {
    return order.indexOf("start") + 1 === order.indexOf("apps")
}

// What follows the apps is the icons and the clock, and nothing else
function trayAfterApps(order) {
    const after = order.slice(order.indexOf("apps") + 1)
    return after.length > 0 && after.indexOf("start") < 0
}

// The width the row would take with all the room the taskbar can get:
// fullRoom, or the room it has now when that is not known (0). The Start
// applet centres the group with it. Not the width shown now: the group
// would be moved into the room its hidden buttons need, and hide more.
function wantedWidth(combine, smallButtons, grouped, ungrouped, available, fullRoom, windows10, closed) {
    return fit(combine, smallButtons, grouped, ungrouped, fullRoom > 0 ? fullRoom : available, windows10, false, closed).width
}

// Where the row starts in the taskbar's own width: centred, or at the
// left edge. Used when the Start button is not next to the taskbar (the
// Start applet centres the whole group when it is).
function rowStart(alignment, rowWidth, containerWidth) {
    if (alignment !== "center")
        return 0
    return Math.max(0, Math.round((containerWidth - rowWidth) / 2))
}

// --- clicks ------------------------------------------------------------

// What a click on a button does. task: { isLauncher, isStartup, isActive,
// isMinimized, childCount }; button: "left" or "middle"; shift, ctrl.
// One of: "launch" (start the pinned app), "newInstance", "activate",
// "minimize", "cycle" (next window of the group), "none".
function clickAction(task, button, shift, ctrl) {
    if (task.isStartup)
        return "none"
    // Windows' Ctrl+Shift+click runs the app elevated; Raye never runs
    // a desktop app as root, so it opens a new window like Shift+click
    if (button === "middle" || shift)
        return task.isLauncher ? "launch" : "newInstance"
    if (button !== "left")
        return "none"
    if (task.isLauncher)
        return "launch"
    if (task.childCount > 1)
        return "cycle"
    if (task.isActive && !task.isMinimized)
        return "minimize"
    return "activate"
}

// The next window of a group after the active one (child rows), or the
// first when none of them is active. activeRow: -1 when none.
function nextInGroup(childCount, activeRow) {
    if (childCount <= 0)
        return -1
    if (activeRow < 0)
        return 0
    return (activeRow + 1) % childCount
}

// --- what the button shows ---------------------------------------------

// The pill under the icon: "none" (pinned, not running), "starting"
// (the app was launched and its window is not there yet: a short pill
// that breathes), "running" (short and grey) or "focused" (long and
// accent).
function indicator(task) {
    if (task.isStartup)
        return "starting"
    if (task.isLauncher)
        return "none"
    if (task.isActive && !task.isMinimized)
        return "focused"
    return "running"
}

function badgeText(count) {
    count = Math.floor(Number(count) || 0)
    if (count <= 0)
        return ""
    return count > 99 ? "99+" : String(count)
}

// --- badges: com.canonical.Unity.LauncherEntry -----------------------------
//
// An application publishes its own unread count on the session bus:
//   Update("application://org.kde.kmail2.desktop",
//          { "count": 5, "count-visible": true })
// Telegram, Discord, Thunderbird, Nextcloud and the GNOME/Elementary
// mail clients all speak it. The badge is then the app's own number,
// not "how many of its notifications are still in the centre".
//
// Everything here returns a NEW object. badgeCounts sits behind a QML
// property binding: a function that edits the map in place changes
// nothing on screen.

// "application://org.kde.kmail2.desktop" -> "org.kde.kmail2", the key
// appKey() gives for the same app. "" for anything else, so rubbish on
// a public bus can never put a badge on an icon.
function launcherEntryKey(appUri) {
    var s = String(appUri || "")
    if (s.indexOf("application://") !== 0)
        return ""
    s = s.substring("application://".length)
    var q = s.indexOf("?")
    if (q >= 0)
        s = s.substring(0, q)
    if (s.indexOf("/") >= 0)
        s = s.substring(s.lastIndexOf("/") + 1)   // a full path is allowed
    try {
        s = decodeURIComponent(s)
    } catch (e) {
        return ""
    }
    if (!isDesktopId(s))
        return ""
    return s.substring(0, s.length - ".desktop".length).toLowerCase()
}

function copyCounts(counts) {
    var next = {}
    for (var k in counts)
        next[k] = counts[k]
    return next
}

// One Update applied to the badges.
//
// An update carries only what changed, so a message about `progress`
// alone must leave the count alone -- it is a different feature of the
// same interface and it is not a badge.
//
// `count` with no `count-visible` is taken as visible. The interface
// says count-visible governs it, and libunity does send both together;
// but reading a lone count as hidden means an app that splits the two
// across two messages never gets a badge at all, which is the defect
// this replaces. A count of 0 still means no badge, so an app that
// wants it gone has a plain way to say so.
function applyLauncherEntry(counts, appUri, properties) {
    var next = copyCounts(counts)
    var key = launcherEntryKey(appUri)
    if (key === "")
        return next
    var p = properties || {}
    var hasCount = "count" in p
    var hasVisible = "count-visible" in p
    if (!hasCount && !hasVisible)
        return next
    var visible = hasVisible ? p["count-visible"] === true : true
    var n = hasCount ? Math.floor(Number(p["count"])) : next[key]
    if (!visible || !isFinite(n) || n <= 0)
        delete next[key]
    else
        next[key] = n
    return next
}

// The application is gone -- it quit, it crashed, it was killed -- and
// will say nothing more. Its badge goes with it. A number nobody can
// clear sends someone into an app to look for a message that is not
// there, which is worse than no badge at all.
function dropLauncherEntry(counts, appUri) {
    var next = copyCounts(counts)
    var key = launcherEntryKey(appUri)
    if (key !== "")
        delete next[key]
    return next
}

// The app's own id for badges: "org.kde.dolphin" from a launcher URL or
// an app id (what notifications carry as desktop-entry).
function appKey(launcherUrl, appId) {
    var id = desktopIdForLauncher(launcherUrl)
    if (id === "")
        id = String(appId || "")
    if (id.length > 8 && id.substring(id.length - 8) === ".desktop")
        id = id.substring(0, id.length - 8)
    return id.toLowerCase()
}

// --- the app a menu or a preview was opened for --------------------------

// A button's place changes while a menu or a preview is open: another app
// closes, a new one starts. They keep taskAt() of the moment they opened,
// { app, windows: [{ id, pid, child }] }, and look its button up again
// before anything is done. null: that app or its windows are gone.
// Otherwise its row now, and those of its windows that are still there.
function findTask(target, controller) {
    if (!target || !controller)
        return null
    var ids = target.windows.map(w => w.id).filter(id => id !== "")
    for (var i = 0, task; (task = controller.taskAt(i)); ++i) {
        var left = task.windows.filter(w => ids.indexOf(w.id) >= 0)
        if (left.length > 0)
            return { row: i, windows: left }
        if (target.windows.length === 0 && target.app !== "" && target.app === task.app)
            return { row: i, windows: [] }
    }
    return null
}

// --- moving a button by dragging it -------------------------------------

// Where a dragged button goes, from where it is now (current, -1 at the
// start): the pointer past the middle of the next button takes that
// button's place, and coming back needs it past the middle of the one that
// moved over. Going back and forth needs a whole button of travel, so a
// shaky hand never makes two buttons swap and swap back.
// How far a dragged button may follow the pointer: from the first slot of
// the row to the last, never over the Start button or past the end.
function clampedShift(index, dx, pitch, count, steps) {
    var lowest = -startOf(index, steps, pitch)
    var highest = steps ? Math.max(0, startOf(count, steps, pitch) - startOf(index + 1, steps, pitch))
                        : Math.max(0, count - 1 - index) * pitch
    return Math.max(lowest, Math.min(highest, dx))
}

function dragSlot(from, current, pointerX, pitch, width, count, steps) {
    var t = current < 0 ? from : current
    if (steps) {
        // the middle of the button shown at place i now
        var middle = i => {
            var shown = shownSteps(steps, from, t)
            return startOf(i, shown, pitch) + shown[i] / 2
        }
        while (t + 1 < count && pointerX > middle(t + 1))
            ++t
        while (t > 0 && pointerX < middle(t - 1))
            --t
        return t
    }
    while (t + 1 < count && pointerX > (t + 1) * pitch + width / 2)
        ++t
    while (t > 0 && pointerX < (t - 1) * pitch + width / 2)
        --t
    return t
}

// The place a button is shown at while another one is dragged from `from`
// to `to`: the ones in between step over by one to make room.
function shiftedSlot(i, from, to) {
    if (from < 0 || to < 0 || i === from)
        return i
    if (from < to && i > from && i <= to)
        return i - 1
    if (from > to && i >= to && i < from)
        return i + 1
    return i
}

// Meta+1...9: which button a number picks, or -1. Buttons hidden behind
// the "..." still count, as in Windows.
function indexForNumber(number, count) {
    var i = Math.floor(number) - 1
    return i >= 0 && i < count ? i : -1
}

// --- pins on several screens -------------------------------------------

// Whether a taskbar shows the pinned apps. "Show my taskbar apps on":
// all taskbars, or (the two other choices) the main taskbar only, the
// copies on the other screens holding just their open windows, as in
// Windows. multiDisplayApps: "all", "main-and-open", "open".
function showPins(multiDisplayApps, mainScreen) {
    return mainScreen || multiDisplayApps === "all" || multiDisplayApps === undefined
}

// The pins of the stock task manager ("applications:x.desktop,...") as
// desktop ids, for moving a taskbar over to this one. "Default browser"
// becomes the browser's own entry when it is known.
function pinnedFromStockLaunchers(launchers, browserId) {
    var list = typeof launchers === "string" ? launchers.split(",") : (launchers || [])
    var out = []
    for (var i = 0; i < list.length; ++i) {
        var s = String(list[i]).trim()
        var id = s === "preferred://browser" ? (isDesktopId(browserId) ? browserId : "")
                                             : desktopIdForLauncher(s)
        if (id !== "" && out.indexOf(id) < 0)
            out.push(id)
    }
    return out
}

// --- the right-click menu ----------------------------------------------

// The rows of an app's right-click menu, top to bottom, as Windows has
// them: recent files, the app's tasks, then the app, pin or unpin, end
// task, close. info: { recent, actions (counts), valid (the app is
// installed), pinned, isLauncher, childCount, endTask }.
// Each row: { kind } with kind one of "header" (+ section "recent" or
// "tasks"), "recent" / "action" (+ at, the index in its list),
// "separator", "app", "pin", "unpin", "endTask", "close".
function jumpListEntries(info) {
    var out = []
    var i
    if (info.recent > 0) {
        out.push({ kind: "header", section: "recent" })
        for (i = 0; i < info.recent; ++i)
            out.push({ kind: "recent", at: i })
    }
    if (info.actions > 0) {
        out.push({ kind: "header", section: "tasks" })
        for (i = 0; i < info.actions; ++i)
            out.push({ kind: "action", at: i })
    }
    if (out.length > 0)
        out.push({ kind: "separator" })
    if (info.valid)
        out.push({ kind: "app" })
    if (info.pinned)
        out.push({ kind: "unpin" })
    else if (info.valid)
        out.push({ kind: "pin" })
    if (!info.isLauncher && info.endTask)
        out.push({ kind: "endTask" })
    if (!info.isLauncher)
        out.push({ kind: "close" })
    return out
}

function streamsOf(streams, task, parentPid, pidMatched) {
    const byId = streams.filter(s => s.portalAppId !== "" && s.portalAppId === task.appId)
    if (byId.length > 0)
        return byId
    const own = streams.filter(s => s.portalAppId === "" && s.pid > 0)
    let byPid = own.filter(s => task.pids.indexOf(s.pid) >= 0)
    if (byPid.length === 0)
        byPid = own.filter(s => task.pids.indexOf(parentPid(s.pid)) >= 0)
    if (byPid.length > 0) {
        pidMatched[task.appName] = true
        return byPid
    }
    if (task.appName === "" || pidMatched[task.appName])
        return []
    return streams.filter(s => s.appName === task.appName)
}

function audioState(streams, normalVolume) {
    if (!streams.some(s => !s.corked))
        return null
    const loudest = Math.max.apply(null, streams.map(s => s.volume))
    return { volume: Math.round(loudest / normalVolume * 100), muted: streams.every(s => s.muted) }
}

function streamVolume(percent, normalVolume) {
    return Math.round(Math.max(0, Math.min(100, percent)) / 100 * normalVolume)
}
