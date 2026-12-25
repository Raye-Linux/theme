// Colours, sizes and pictures of the sign-in screens.
//
// The sign-in surfaces are always light text on a picture, whatever the
// app theme (like Windows), and the SDDM greeter runs as a user with no
// colour scheme at all: so every value here is a constant, nothing is
// read from Plasma or Kirigami.
//
// The accessibility state (high contrast, larger text) lives here too,
// so one toggle reaches every piece of the screen at once.
//
// The type is RayePalette (see qmldir): QtQuick already has a Palette
// type, and it wins over a module's own Palette in every file.
pragma Singleton

import QtQuick

QtObject {
    id: palette

    // --- pictures ----------------------------------------------------
    // Installed by raye-theme. The tests and the gallery point these at
    // the repo.
    property url assets: "file:///usr/share/raye/signin/"
    property url wallpaperDir: "file:///usr/share/wallpapers/Raye/contents/images/"
    // the Windows 7 look's own picture
    property url auroraDir: "file:///usr/share/wallpapers/Raye-Aurora/contents/images/"
    // the retro look's own picture, by night: the text over it is light
    property url bayDir: "file:///usr/share/wallpapers/Raye-Bay/contents/images_dark/"
    property url eye: "file:///usr/share/pixmaps/raye-eye.png"

    readonly property url defaultFace: assets.toString() + "face-512.png"

    function icon(name) {
        return assets.toString() + "icons/" + name + ".svg"
    }

    // The default Raye picture for a screen <pixelHeight> device pixels high.
    function defaultPicture(pixelHeight) {
        if (ownPicture !== "")
            return ownPicture + (pixelHeight > 1080 ? "3840x2160.jpg" : "1920x1080.jpg")
        if (blue)
            return (retro ? bayDir : auroraDir).toString() + (pixelHeight > 1080 ? "3840x2160.jpg" : "1920x1080.jpg")
        return wallpaperDir.toString() + (pixelHeight > 1080 ? "3840x2160.png" : "1920x1080.png")
    }

    // The same picture blurred and tinted at build time, for the software
    // scene graph, which draws no blur. The sign-in tint is baked in.
    function defaultBlurred(pixelHeight) {
        return assets.toString() + (pixelHeight > 1080 ? "raye-night-blur-3840.jpg"
                                                       : "raye-night-blur-1920.jpg")
    }

    function isDefaultPicture(url) {
        var s = url.toString()
        return s === defaultPicture(1080) || s === defaultPicture(2160)
    }

    // --- the look: rayeshellrc [Appearance] Look ------------------------
    // The lock screen runs as the user and follows their look. The SDDM
    // greeter has no user: it gets the system's look (/etc/xdg), or the
    // default when the reader plugin is not there. forceLook pins it.
    property string forceLook: ""
    readonly property QtObject _lookReader: makeLookReader()
    readonly property string look: knownLook(forceLook !== "" ? forceLook
                                             : _lookReader ? _lookReader.look : "windows11")
    readonly property string base: ["windows11", "windows10", "windows7", "retro"].indexOf(look) >= 0 ? look : _lookReader.base(look)
    readonly property bool windows7: base === "windows7"
    readonly property bool retro: base === "retro"
    // a look that is only a file: its accent, its corners, and the dark
    // version of its picture (the text over it is light)
    readonly property bool filed: base !== look
    readonly property var _own: filed ? _lookReader.values(look, true) : ({})
    readonly property string ownPicture: filed && _lookReader.wallpaper(look) !== ""
                                         ? "file:///usr/share/wallpapers/" + _lookReader.wallpaper(look) + "/contents/images_dark/" : ""
    readonly property color ownAccent: _own.accent ?? "#7b3cff"
    readonly property bool square: filed && base === "windows10"
    // the looks in Raye's blue, on a picture of their own
    readonly property bool blue: windows7 || retro

    function knownLook(value) {
        return ["windows11", "windows10", "windows7", "retro"].indexOf(value) >= 0 || (_lookReader && value === _lookReader.look) ? value : "windows11"
    }

    function makeLookReader() {
        try {
            return Qt.createQmlObject("import org.raye.ui.effects\nLookReader {}", palette, "LookReader")
        } catch (e) {
            return null
        }
    }

    // --- accessibility ------------------------------------------------
    property bool highContrast: false
    property bool largerText: false
    readonly property real textScale: largerText ? 1.25 : 1.0

    // --- colours -----------------------------------------------------
    readonly property color night: "#100f13"
    readonly property color nightHigh: "#1b1a20"

    readonly property color text: highContrast ? "#ffffff" : "#f1f0f4"
    readonly property color textSecondary: highContrast ? "#ffffff" : "#b5b3bc"
    readonly property color accent: highContrast ? "#ffd400" : blue ? "#2f6fcf" : ownAccent
    readonly property color accentHover: highContrast ? "#ffe24d" : blue ? "#4a86e0" : filed ? Qt.lighter(ownAccent, 1.15) : "#8950ff"
    readonly property color accentPressed: highContrast ? "#e6bf00" : blue ? "#255bb0" : filed ? Qt.darker(ownAccent, 1.15) : "#6a2fe6"
    readonly property color textOnAccent: highContrast ? "#000000" : "#ffffff"
    readonly property color glow: blue ? "#2f6fcf" : ownAccent
    // the inner, lighter part of the glow behind the big account picture
    readonly property color glowCore: blue ? "#6fb4ff" : filed ? Qt.lighter(ownAccent, 1.4) : "#c040ff"
    readonly property color error: "#ff7a9a"
    readonly property color warning: "#ffb84d"
    readonly property color warningBand: highContrast ? "#000000" : "#2effb84d"

    // tint over the picture: lock view 45 %, sign-in view 62 %
    readonly property real lockTint: 0.45
    readonly property real signInTint: 0.62
    // no blur (software scene graph, no pre-blurred file): a stronger tint
    readonly property real flatTint: 0.80
    // the picture of a blue look is drawn sharp and nearly as it is, on
    // the sign-in view too
    readonly property real artTint: 0.18

    readonly property color fieldFill: highContrast ? "#000000" : blue ? "#d9142238" : "#c71b1a20"
    readonly property color fieldBorder: highContrast ? "#ffffff" : blue ? "#8cffffff" : "#38f1f0f4"
    readonly property color hoverFill: highContrast ? "#33ffffff" : "#14f1f0f4"
    readonly property color pressFill: highContrast ? "#1affffff" : "#0af1f0f4"
    readonly property color selectedFill: highContrast ? "#33ffffff" : "#1ff1f0f4"
    readonly property color ring: highContrast ? "#ffffff" : "#33f1f0f4"

    readonly property color flyoutFill: highContrast ? "#000000" : blue ? "#eb1c2f4d" : "#eb1b1a20"
    // the plate of the security screen, on the blurred picture
    readonly property color plateFill: highContrast ? "#000000" : blue ? "#d11c2f4d" : "#b81a1028"
    readonly property color plateShadow: blue ? "#1a020810" : "#1a05030d"
    readonly property color flyoutBorder: highContrast ? "#ffffff" : blue ? "#59ffffff" : "#1af1f0f4"

    readonly property color shadow: "#73000000"
    readonly property color dim: "#99000000"

    // focus ring: accent, or yellow and thicker in high contrast
    readonly property color focus: highContrast ? "#ffd400" : "#f1f0f4"
    readonly property int focusWidth: highContrast ? 3 : 2

    // --- type --------------------------------------------------------
    readonly property string displayFamily: "Inter Display"
    readonly property string family: "Inter"

    // --- shapes ------------------------------------------------------
    readonly property int controlRadius: blue ? 3 : square ? 0 : 4
    readonly property int fieldRadius: blue ? 3 : square ? 0 : 6
    readonly property int flyoutRadius: retro ? 4 : windows7 ? 6 : square ? 0 : 8
    // distance of the corner bar and the user list from the screen edges
    readonly property int edge: 24
    readonly property int listEdge: 48
}
