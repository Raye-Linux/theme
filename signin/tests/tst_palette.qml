import QtQuick
import QtTest
import org.raye.signin
import "Setup.js" as Setup

TestCase {
    id: test
    name: "Palette"
    width: 640
    height: 360
    when: windowShown
    // a TestCase is hidden by default, and so is everything made in it
    visible: true

    function initTestCase() {
        Setup.assets(RayePalette)
    }

    function cleanup() {
        RayePalette.highContrast = false
        RayePalette.largerText = false
        RayePalette.forceLook = ""
    }

    // the Windows 7 look: Raye's blue instead of the violet, small corners
    function test_windows7_look() {
        compare(RayePalette.look, "windows11")
        RayePalette.forceLook = "windows7"
        compare(RayePalette.look, "windows7")
        verify(RayePalette.windows7)
        verify(Qt.colorEqual(RayePalette.accent, "#2f6fcf"))
        verify(Qt.colorEqual(RayePalette.glow, RayePalette.accent))
        verify(RayePalette.accentHover.b > RayePalette.accentHover.r)
        verify(RayePalette.accentPressed.b > RayePalette.accentPressed.r)
        verify(RayePalette.plateFill.b > RayePalette.plateFill.r * 2, "no violet on the security screen")
        compare(RayePalette.controlRadius, 3)
        compare(RayePalette.fieldRadius, 3)
        compare(RayePalette.flyoutRadius, 6)
        // high contrast wins over any look
        RayePalette.highContrast = true
        verify(Qt.colorEqual(RayePalette.accent, "#ffd400"))
        RayePalette.highContrast = false
        // a value nobody knows is the default look
        RayePalette.forceLook = "glass9"
        compare(RayePalette.look, "windows11")
        verify(Qt.colorEqual(RayePalette.accent, "#7b3cff"))
        verify(Qt.colorEqual(RayePalette.plateFill, "#b81a1028"))
        compare(RayePalette.fieldRadius, 6)
    }

    // its own picture is drawn sharp and nearly as it is on both views; one
    // the person chose is blurred and tinted as ever
    function test_windows7_picture() {
        RayePalette.forceLook = "windows7"
        verify(RayePalette.defaultPicture(1080).toString().match(/Raye-Aurora\/contents\/images\/1920x1080\.jpg$/))
        verify(RayePalette.defaultPicture(2160).toString().match(/Raye-Aurora\/contents\/images\/3840x2160\.jpg$/))
        var b = createTemporaryObject(sevenBackdrop, test)
        verify(b.art)
        compare(b.tint, RayePalette.artTint)
        verify(!b.usesPreblurred)
        verify(!b.usesBlurEffect)
        compare(b.blurredSource.toString(), "")
        b.source = "file:///tmp/other.png"
        verify(!b.art)
        compare(b.tint, RayePalette.signInTint)
    }

    // the retro look: the same blue, its own picture by night, small flyouts
    function test_retro_look() {
        RayePalette.forceLook = "retro"
        compare(RayePalette.look, "retro")
        verify(!RayePalette.windows7)
        verify(Qt.colorEqual(RayePalette.accent, "#2f6fcf"))
        compare(RayePalette.flyoutRadius, 4)
        verify(RayePalette.defaultPicture(1080).toString().match(/Raye-Bay\/contents\/images_dark\/1920x1080\.jpg$/))
        var b = createTemporaryObject(sevenBackdrop, test)
        verify(b.art)
        compare(b.tint, RayePalette.artTint)
    }

    // the account picture: square in a glass frame, round in the other looks
    function test_windows7_account_picture() {
        var p = createTemporaryObject(sevenFace, test)
        var frame = findChild(p, "glassFrame")
        verify(!frame.visible)
        RayePalette.forceLook = "windows7"
        verify(frame.visible)
        var square = findChild(p, "squarePicture")
        tryCompare(square, "status", Image.Ready)
        compare(square.width, square.height)
        compare(square.width, 192 - 2 * p.frameWidth)
        RayePalette.highContrast = true
        verify(!frame.visible)
    }

    Component { id: sevenBackdrop; Backdrop { width: 320; height: 180; blurred: true } }
    Component { id: sevenFace; UserPicture { } }

    function test_colours() {
        verify(Qt.colorEqual(RayePalette.text, "#f1f0f4"))
        verify(Qt.colorEqual(RayePalette.textSecondary, "#b5b3bc"))
        verify(Qt.colorEqual(RayePalette.accent, "#7b3cff"))
        verify(Qt.colorEqual(RayePalette.glow, RayePalette.accent))
        verify(Qt.colorEqual(RayePalette.error, "#ff7a9a"))
        compare(RayePalette.lockTint, 0.45)
        compare(RayePalette.signInTint, 0.62)
    }

    function test_high_contrast() {
        RayePalette.highContrast = true
        verify(Qt.colorEqual(RayePalette.text, "#ffffff"))
        verify(Qt.colorEqual(RayePalette.focus, "#ffd400"))
        compare(RayePalette.focusWidth, 3)
    }

    function test_larger_text() {
        compare(RayePalette.textScale, 1.0)
        RayePalette.largerText = true
        compare(RayePalette.textScale, 1.25)
    }

    function test_pictures() {
        verify(RayePalette.icon("power").toString().match(/assets\/signin\/icons\/power\.svg$/))
        verify(RayePalette.defaultPicture(1080).toString().match(/1920x1080\.png$/))
        verify(RayePalette.defaultPicture(2160).toString().match(/3840x2160\.png$/))
        verify(RayePalette.defaultBlurred(1080).toString().match(/raye-night-blur-1920\.jpg$/))
        verify(RayePalette.isDefaultPicture(RayePalette.defaultPicture(1080)))
        verify(!RayePalette.isDefaultPicture("file:///tmp/other.png"))
    }

    Component {
        id: backdropComponent
        Backdrop {
            width: 640
            height: 360
        }
    }

    // the software scene graph draws no blur: the pre-blurred picture of
    // the default wallpaper stands in, or a stronger tint
    function test_backdrop_software_fallback() {
        var b = createTemporaryObject(backdropComponent, test)
        verify(b)
        if (!b.software) {
            // with a GPU the blur is drawn live
            verify(!b.usesBlurEffect)
            b.blurred = true
            verify(b.usesBlurEffect)
            verify(!b.usesPreblurred)
            return
        }
        verify(!b.usesPreblurred)
        b.blurred = true
        tryCompare(b, "usesPreblurred", true)
        b.source = Qt.resolvedUrl("../../assets/signin/face-512.png")
        compare(b.blurredSource.toString(), "")
        verify(!b.usesPreblurred)
    }

    Component {
        id: pictureComponent
        UserPicture {}
    }

    function test_user_picture_fallback() {
        var p = createTemporaryObject(pictureComponent, test)
        compare(p.shown, RayePalette.defaultFace)
        p.source = "file:///nonexistent/face.png"
        tryCompare(p, "shown", RayePalette.defaultFace)
        var other = Qt.resolvedUrl("../../assets/signin/face-256.png")
        p.source = other
        tryVerify(function () { return p.shown.toString() === other.toString() })
        // the picture and nothing around it, whatever its size
        compare(p.children.filter(c => c.visible).length, 1)
    }
}
