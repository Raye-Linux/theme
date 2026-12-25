// The shell's own sizes, colours and timings: the taskbar, its buttons
// and pills, the flyouts. Colours, radii and type come from the Raye
// design tokens (org.raye.ui Tokens), so Night, Day and the user's accent
// follow; this file only names what is the shell's.
//
//   import org.raye.shell
//   Rectangle { color: ShellTokens.hoverFill; radius: ShellTokens.radiusButton }
//
// Easing curves for animations are on Motion (Motion.entrance, .exit,
// .pointToPoint); the durations here follow the user's animation speed
// and are 0 when animations are off.
pragma Singleton

import QtQuick
import org.raye.ui
import org.raye.shell

QtObject {
    // --- taskbar ----------------------------------------------------------
    readonly property int taskbarHeight: ShellSettings.barHeight
    // the screen edge the bar sits on ([Taskbar] Position), and whether it
    // stands on a side (its buttons stacked, its "height" then its width)
    readonly property string barEdge: BarEdge.normal(ShellSettings.position)
    readonly property bool barVertical: BarEdge.vertical(barEdge)
    // "Show smaller taskbar buttons"
    readonly property int taskbarSmallHeight: 32
    readonly property int buttonSize: Math.min(taskbarHeight - 8, 56)
    readonly property int buttonSmallSize: 32
    readonly property int iconSize: Math.min(ShellSettings.iconSize, buttonSize - 4)
    readonly property int iconSmallSize: 16
    // one button to the next
    readonly property int buttonPitch: buttonSize + 4
    readonly property int taskPitch: windows10 ? 48 : buttonPitch
    // an app's icon on the taskbar: larger on the glass buttons of the
    // Windows 7 look, which are as tall as the bar
    readonly property int taskIconSize: windows7 ? Math.min(ShellSettings.iconSize + 6, taskbarHeight - 8) : iconSize
    // the round Start button of the Windows 7 look
    readonly property int startOrbSize: Math.min(taskbarHeight - 4, 44)
    // the clock, the bell and the tray buttons: as tall as the bar in the
    // Windows 10, 7 and retro looks, a backplate inside it in the Windows 11 one
    readonly property int trayButtonSize: windows10 || classic ? taskbarHeight : buttonSize
    // a labelled button when apps are not combined
    readonly property int labelButtonMinWidth: 160
    readonly property int labelButtonMaxWidth: 200
    // margin of the group when left aligned
    readonly property int edgeMargin: 8
    readonly property int showDesktopWidth: classic ? 15 : 8

    // the indicator under an open app: short and grey, long and accent
    // for the one in use
    readonly property int pillHeight: 3
    readonly property int pillShort: 6
    readonly property int pillLong: 16
    readonly property int badgeSize: 16

    // --- flyouts ----------------------------------------------------------
    // space between the taskbar and a flyout; in the Windows 10 look they
    // sit on it
    readonly property int flyoutGap: windows10 ? 0 : 12
    // the same for Start, which sits on the taskbar in the Windows 7 look too
    readonly property int startGap: windows10 || classic ? 0 : 12
    // how close to the sides of the screen a menu may come
    readonly property int screenGap: windows10 ? 0 : 8
    readonly property int startWidth: 640
    readonly property int startMaxHeight: 720
    readonly property int quickSettingsWidth: 360
    readonly property int toggleTileWidth: 104
    readonly property int toggleTileHeight: 48
    readonly property int splitTileArrowWidth: 32
    // the panel and its tiles in the Windows 10 look, four to a row
    readonly property int actionCenterWidth: 396
    readonly property int squareTileWidth: 90
    readonly property int squareTileHeight: 64

    // --- shape ------------------------------------------------------------
    // [Appearance] Look=windows10: every corner of the shell is square
    readonly property bool windows10: ShellSettings.windows10
    // [Appearance] Look=windows7: glass, with small corners
    readonly property bool windows7: ShellSettings.windows7
    // [Appearance] Look=retro: a blue bar, a teal Start button, plain sheets
    readonly property bool retro: ShellSettings.retro
    readonly property bool classic: ShellSettings.classic
    // the bar, and the bands of Start: its top line, its light, its shade
    readonly property list<color> retroBar: Tokens.night ? ["#4c78c4", "#2a56a4", "#1b3c7c"] : ["#7fb0fa", "#3a78e6", "#1f57cc"]
    // the end of the bar with the icons and the clock
    readonly property list<color> retroTray: Tokens.night ? ["#5a9ccb", "#2a6d9f", "#1f5380"] : ["#8fd0fa", "#3a9ae0", "#2380c6"]
    // the key of a window: open, under the pointer, in use
    readonly property list<color> retroKey: Tokens.night ? ["#3d6cbf", "#4a7bd0", "#17336b"] : ["#5290f2", "#6ba4fb", "#1a48ab"]
    // the glass is see-through: off with "Transparency effects" and by
    // itself where the compositor has no blur (AcrylicSurface.frosted)
    readonly property color glassTint: Tokens.night ? "#1B2B45" : "#76A0D6"
    // the same glass where nothing shows through: no blur, transparency
    // turned off, or a maximised window behind the bar
    readonly property color glassSolid: Tokens.night ? "#22324B" : "#A9C4E6"
    // this look, or an opacity the person chose, paints the taskbar itself
    // (BarBackground) instead of the desktop theme's picture
    readonly property bool barPainted: classic || Tokens.ownOpacity || Tokens.barTint > 0
    readonly property real glassBarAlpha: Tokens.seeThrough(Qt.rgba(0, 0, 0, Tokens.night ? 0.62 : 0.50)).a
    readonly property color glassEdge: Tokens.night ? Qt.rgba(1, 1, 1, 0.30) : Qt.rgba(1, 1, 1, 0.60)
    readonly property color glassRim: Tokens.night ? Qt.rgba(0, 0, 0, 0.60) : Qt.rgba(0.10, 0.17, 0.30, 0.55)
    readonly property real radiusButton: Tokens.ownCorners ? Tokens.radiusControl : windows10 ? 0 : classic ? 3 : Tokens.radiusControl
    readonly property real radiusFlyout: Tokens.ownCorners ? Tokens.radiusOverlay : windows10 ? 0 : windows7 ? 6 : retro ? 4 : Tokens.radiusOverlay
    readonly property real radiusTooltip: Tokens.ownCorners ? Tokens.radiusTooltip : windows10 ? 0 : Tokens.radiusTooltip

    // --- colours ----------------------------------------------------------
    readonly property color text: Tokens.textPrimary
    // a tile of the Windows 10 Start: the sheet with some of the accent in it
    readonly property color tileFill: Tokens.mix(Tokens.acrylicTintSolid, Tokens.accent, Tokens.night ? 0.30 : 0.16)
    readonly property color textSecondary: Tokens.textSecondary
    readonly property color accent: Tokens.accent
    readonly property color textOnAccent: Tokens.textOnAccent
    // the light over the accent in a look with glossy keys (GlossFace):
    // brighter above the middle, a dark edge
    readonly property var accentGloss: ({
        stops: ["#59ffffff", "#1affffff", "#00ffffff", "#1fffffff"],
        border: "#66000000", light: "#59ffffff"
    })
    readonly property color taskbar: Tokens.barTint > 0 ? Tokens.seeThrough(taskbarSolid) : Tokens.acrylicTaskbar
    readonly property color taskbarSolid: Tokens.barTint > 0 ? Tokens.mix(Tokens.acrylicTaskbarSolid, accent, Tokens.barTint) : Tokens.acrylicTaskbarSolid
    // Start of a look where it covers the screen
    readonly property color startFill: Tokens.mix(Tokens.acrylicTintSolid, accent, Tokens.startTint)
    // the taskbar keeps its own shade in either mode: what sits on it
    // takes its colours from these, not from the page colours
    readonly property bool taskbarDark: retro || Tokens.luminance(taskbarSolid) < 0.5
    readonly property color taskbarText: taskbarDark ? "#f1f0f4" : "#17151c"
    readonly property color taskbarHoverFill: taskbarDark ? Qt.rgba(1, 1, 1, Tokens.barTint > 0.4 ? 0.14 : 0.06) : Qt.rgba(0.090, 0.082, 0.110, 0.05)
    readonly property color taskbarPressFill: taskbarDark ? Qt.rgba(1, 1, 1, 0.04) : Qt.rgba(0.090, 0.082, 0.110, 0.03)
    readonly property color taskbarSelectedFill: taskbarDark ? Qt.rgba(1, 1, 1, Tokens.barTint > 0.4 ? 0.22 : 0.09) : Qt.rgba(0.090, 0.082, 0.110, 0.07)
    // the accent on the bar; on a bar that has the accent itself, the text's colour
    readonly property color taskbarAccent: Tokens.barTint > 0.4 ? taskbarText : accent
    readonly property color pillRunningOnTaskbar: Qt.alpha(taskbarText, 0.55)
    // the sheets of the Windows 11 look stand out from the windows and the
    // taskbar under them: a step lighter at night (by day they are white)
    readonly property color acrylic: windows7 ? Tokens.seeThrough(Tokens.night ? Qt.rgba(0.11, 0.17, 0.27, 0.72) : Qt.rgba(0.86, 0.91, 0.97, 0.74))
                                   : retro ? acrylicSolid : windows10 || !Tokens.night ? Tokens.acrylicTint : Tokens.seeThrough("#d12a2832")
    readonly property color acrylicSolid: windows7 ? (Tokens.night ? "#2B313C" : "#E4ECF6")
                                        : retro ? (Tokens.night ? "#2a2d35" : "#f4f3ee")
                                        : windows10 || !Tokens.night ? Tokens.acrylicTintSolid : "#28262f"
    // the 1 px light line inside every surface, white 8 % at night
    readonly property color stroke: windows7 ? glassRim : retro ? (Tokens.night ? "#0f1c38" : "#1b479f") : Tokens.strokeSurface
    // the faint violet rim of the surface that has the focus
    readonly property color focusRim: Qt.alpha(Tokens.accent, Tokens.night ? 0.35 : 0.25)
    readonly property color hoverFill: Tokens.fillSubtleHover
    readonly property color pressFill: Tokens.fillSubtlePressed
    // a button that is on (the app in use, an open flyout)
    readonly property color selectedFill: Tokens.night ? Qt.rgba(1, 1, 1, 0.09) : Qt.rgba(0.090, 0.082, 0.110, 0.07)
    readonly property color pillRunning: Qt.alpha(Tokens.textPrimary, 0.55)
    readonly property color attention: "#e0a458"
    readonly property color badge: Tokens.accent
    readonly property color tooltip: Tokens.bgTooltip
    readonly property color separator: Tokens.strokeDivider

    // --- type -------------------------------------------------------------
    readonly property font caption: Tokens.caption
    readonly property font body: Tokens.body
    readonly property font bodyStrong: Tokens.bodyStrong

    // --- motion -----------------------------------------------------------
    readonly property int durationFaster: Tokens.durationFaster
    readonly property int durationFast: Tokens.durationFast
    readonly property int durationNormal: Tokens.durationNormal
    readonly property int durationSlow: Tokens.durationSlow
    readonly property real pressScale: 0.9
    // an app's icon hops when it starts
    readonly property int launchHop: 6
    // the Raye eye on the Start button blinks when pressed
    readonly property int blinkClosed: Tokens.durationFaster
    readonly property int blinkOpen: Tokens.durationFast
    // a flyout slides this far in as it opens; the Windows 10 Start comes
    // up from the taskbar, a longer way
    readonly property int flyoutSlide: 40
    readonly property int startSlide: windows10 ? 120 : flyoutSlide
    readonly property int menuSlide: 8
    readonly property int tooltipDelay: 500
    // the next tooltip, while one was just shown
    readonly property int tooltipReshowDelay: 100
}
