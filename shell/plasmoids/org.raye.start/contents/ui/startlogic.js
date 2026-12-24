// The Start applet's decisions, as plain functions so they can be tested
// without Plasma: which buttons the taskbar shows for each search style,
// how far the Start button moves so Start, Search, Task view and the
// apps sit in the middle of the screen, and where the Start popup opens
// and how big it is.
.pragma library

var buttonSize = 40         // eye, search icon and Task view buttons
var buttonGap = 4           // so the pitch matches the apps' 44
var searchBoxWidth = 232    // the search pill
var searchBoxHeight = 32
var searchLabelWidth = 104  // glass and "Search", the icon-and-label style
var edgeMargin = 8          // the group's margin when left aligned
var flyoutGap = 12          // between the taskbar and the popup
var startWidth = 640        // six pins of 96 between two sides of 32
var startMaxHeight = 720
var screenMargin = 24       // room kept above a popup on a short screen

// The search style of Settings: "box", "iconlabel", "icon" or "hidden";
// the first plan's "iconLabel" is read too. Anything else is the box.
function searchStyle(value) {
    var v = String(value || "")
    if (v === "iconLabel")
        return "iconlabel"
    if (v === "box" || v === "iconlabel" || v === "icon" || v === "hidden")
        return v
    return "box"
}

function searchWidth(style) {
    switch (searchStyle(style)) {
    case "hidden": return 0
    case "icon": return buttonSize
    case "iconlabel": return searchLabelWidth
    default: return searchBoxWidth
    }
}

// The width of the row of buttons: eye, search (per style), Task view,
// each followed by the 4 px gap so the apps carry on at the same pitch.
function rowWidth(style, taskView) {
    var w = buttonSize + buttonGap
    var s = searchWidth(style)
    if (s > 0)
        w += s + buttonGap
    if (taskView)
        w += buttonSize + buttonGap
    return w
}

// How much room the Start applet leaves before its buttons so the group
// (its row plus the taskbar's apps) is centred on the screen, or starts
// 8 px from the left edge. startX: where the applet begins on the screen
// (screen coordinates, without that room). Never negative: when the
// group is wider than what is left, it starts where the applet starts.
// spare: the most it may leave with every app still fitting before the
// clock; the group moves left of the middle rather than hide apps.
function leadingSpace(alignment, screenWidth, startX, rowW, appsW, spare) {
    if (alignment === "left")
        return Math.max(0, edgeMargin - startX)
    var groupLeft = Math.round((screenWidth - (rowW + appsW)) / 2)
    var room = groupLeft - startX
    return Math.max(0, spare === undefined ? room : Math.min(room, Math.floor(spare)))
}

// The sizes a person can pick: how much taller or lower Start gets.
function sizeFactor(size) {
    return size === "small" ? 0.78 : size === "large" ? 1.2 : 1
}

// The popup: 640 wide on every screen (`columns` pins of 96 in the small and
// large sizes), as tall as 720 or what the screen has above the taskbar less 24 px.
function popupSize(screenWidth, screenHeight, panelHeight, size, columns) {
    var wide = columns ? startWidth + (columns - 6) * 96 : startWidth
    var w = Math.min(wide, Math.max(0, screenWidth - 2 * edgeMargin))
    var h = Math.min(Math.round(startMaxHeight * sizeFactor(size)), screenHeight - panelHeight - screenMargin)
    return { width: w, height: Math.max(0, h) }
}

// Where it opens (screen coordinates of its top-left corner): 12 px above
// the taskbar, centred on the screen, or at the left edge when the
// taskbar is left aligned; never off the screen.
//   screen: { x, y, width, height }, panelTop: the taskbar's top edge
function popupPosition(alignment, screen, panelTop, width, height) {
    var x = alignment === "left" ? screen.x + flyoutGap
                                 : screen.x + Math.round((screen.width - width) / 2)
    x = Math.max(screen.x, Math.min(x, screen.x + screen.width - width))
    var y = Math.max(screen.y, panelTop - flyoutGap - height)
    return { x: x, y: y }
}

// A key that starts a search when typed in Start: a character a person
// would type, not Tab, Enter, Escape or a lone modifier.
function isTypedText(text, ctrl, alt, meta) {
    if (ctrl || alt || meta)
        return false
    if (typeof text !== "string" || text.length === 0)
        return false
    var c = text.charCodeAt(0)
    return c >= 0x20 && c !== 0x7f
}

// --- the Windows 10 look --------------------------------------------------
// The buttons fill the taskbar's height and sit side by side, from the
// left edge: the eye, a wide square search box, Task view.
var w10 = {
    buttonWidth: 48,
    searchBoxWidth: 344,
    railWidth: 48,          // Start's slim column of icons on the left
    listWidth: 296,         // the list of apps
    tilesLeft: 8,           // room before and after the tiles
    tilesRight: 24,
    groupWidth: 320,        // tileslogic.js groupWidth
    groupGap: 32,
    maxHeight: 720
}

// Windows 10 has no icon-and-label search: that style is the box there
function searchWidth10(style) {
    switch (searchStyle(style)) {
    case "hidden": return 0
    case "icon": return w10.buttonWidth
    default: return w10.searchBoxWidth
    }
}

function rowWidth10(style, taskView) {
    return w10.buttonWidth + searchWidth10(style) + (taskView ? w10.buttonWidth : 0)
}

// Start: the rail, the list and the columns of tile groups, as tall as 720
// or what is above the taskbar; it sits on the taskbar, against the left edge.
function popupSize10(screenWidth, screenHeight, panelHeight, columns, size) {
    columns = Math.max(1, columns || 1)
    var w = w10.railWidth + w10.listWidth + w10.tilesLeft + w10.tilesRight
            + columns * w10.groupWidth + (columns - 1) * w10.groupGap
    w = Math.min(w, Math.max(0, screenWidth))
    var h = Math.min(Math.round(w10.maxHeight * sizeFactor(size)), screenHeight - panelHeight)
    return { width: w, height: Math.max(0, h) }
}

// ---- the Windows 7 look: two columns --------------------------------
var w7 = {
    pad: 7,                 // around the two columns
    gap: 6,                 // between them
    leftWidth: 252,         // the panel of programs
    rightWidth: 150,        // the column on the glass
    maxHeight: 560,
    rowHeight: 38,          // a program
    iconSize: 28,
    allProgramsHeight: 28,
    searchHeight: 26,
    resultHeight: 28,       // something the search box found
    resultHeaderHeight: 24,
    pictureSize: 64,
    linkHeight: 31,
    lineHeight: 11,
    powerHeight: 26
}

// Start: the panel and the column, as tall as 560 or what is above the
// taskbar; it sits on the taskbar, against the left edge (popupPosition10).
function popupSize7(screenWidth, screenHeight, panelHeight, size) {
    var w = 2 * w7.pad + w7.leftWidth + w7.gap + w7.rightWidth
    w = Math.min(w, Math.max(0, screenWidth))
    var h = Math.min(Math.round(w7.maxHeight * sizeFactor(size)), screenHeight - panelHeight)
    return { width: w, height: Math.max(0, h) }
}

// The rows of the panel: every pin that fits, then the most used programs
// that are not pinned, until `fit` rows. `first` marks the first row of
// the second group (a line is drawn above it).
//   pins, used: [{ id, name, icon, row }]
function programRows7(pins, used, fit) {
    var out = []
    var seen = {}
    fit = Math.max(0, fit || 0)
    for (var i = 0; pins && i < pins.length && out.length < fit; ++i) {
        var p = pins[i]
        if (seen[p.id])
            continue
        seen[p.id] = true
        out.push({ kind: "pin", id: p.id, name: p.name, icon: p.icon, row: p.row, first: out.length === 0 })
    }
    var firstUsed = true
    for (var j = 0; used && j < used.length && out.length < fit; ++j) {
        var u = used[j]
        if (seen[u.id])
            continue
        seen[u.id] = true
        out.push({ kind: "used", id: u.id, name: u.name, icon: u.icon, row: u.row, first: firstUsed })
        firstUsed = false
    }
    return out
}

// The right column: the person, their folders, the PC, Settings. "" is a line.
function sideLinks7() {
    return ["account", "",
            "personal", "documents", "pictures", "music", "videos", "downloads", "",
            "files", "network", "",
            "settings"]
}

// How far a floating taskbar stands from the left edge of the screen, read
// on the panel around `item`; 0 for one that is attached.
function barInset(item) {
    for (var i = item; i; i = i.parent) {
        if (i.leftFloatingPadding !== undefined)
            return i.leftFloatingPadding
    }
    return 0
}

// startX: where the Start button is (screen coordinates), the left edge
// when it is not given; the popup opens above it, never off the screen
function popupPosition10(screen, panelTop, width, height, startX) {
    var x = startX === undefined ? screen.x : startX
    x = Math.max(screen.x, Math.min(x, screen.x + screen.width - width))
    return { x: x, y: Math.max(screen.y, panelTop - height) }
}
