// A round account picture. Without a picture (or when it fails to load)
// the Raye default face shows.
// Drawn with a Canvas so the circle is smooth with or without a GPU
// (MultiEffect masks do not draw under the software scene graph). In the
// Windows 7 look the picture is square, in a glass frame.
import QtQuick

Item {
    id: root

    property url source: ""
    property int size: 192

    readonly property url shown: (source.toString() === "" || probe.status === Image.Error)
                                 ? RayePalette.defaultFace : source
    readonly property real dpr: Screen.devicePixelRatio

    implicitWidth: size
    implicitHeight: size

    Accessible.role: Accessible.Graphic
    Accessible.ignored: true

    // the glass frame: light from above, a dark rim with a light line in it
    readonly property bool framed: RayePalette.windows7 && !RayePalette.highContrast
    readonly property int frameWidth: Math.max(3, Math.round(size * 0.07))

    Rectangle {
        objectName: "glassFrame"
        anchors.fill: parent
        visible: root.framed
        radius: Math.max(3, Math.round(root.size * 0.04))
        border.width: 1
        border.color: "#a60a1626"
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#b3ffffff" }
            GradientStop { position: 0.5; color: "#66cfe2fb" }
            GradientStop { position: 0.51; color: "#5976a0d6" }
            GradientStop { position: 1.0; color: "#8ca9c8ee" }
        }
        Rectangle {
            anchors.fill: parent
            anchors.margins: 1
            radius: parent.radius - 1
            color: "transparent"
            border.width: 1
            border.color: "#a6ffffff"
        }
        Rectangle {
            anchors.fill: squared
            anchors.margins: -1
            color: "#a60a1626"
        }
        Image {
            id: squared
            objectName: "squarePicture"
            anchors.fill: parent
            anchors.margins: root.frameWidth
            source: root.framed ? root.shown : ""
            sourceSize: Qt.size(root.size * root.dpr, root.size * root.dpr)
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            smooth: true
        }
    }

    // only to learn whether the picture loads
    Image {
        id: probe
        visible: false
        source: root.source
        sourceSize: Qt.size(root.size * root.dpr, root.size * root.dpr)
        asynchronous: true
    }

    Canvas {
        id: disc
        anchors.fill: parent
        antialiasing: true
        visible: !root.framed

        property string loaded: ""

        function load() {
            if (root.framed)
                return
            var url = root.shown.toString()
            if (url === "")
                return
            if (isImageLoaded(url))
                requestPaint()
            else
                loadImage(url)
        }

        Component.onCompleted: load()
        onImageLoaded: requestPaint()
        onWidthChanged: requestPaint()
        Connections {
            target: root
            function onShownChanged() { disc.load() }
            function onFramedChanged() { disc.load() }
        }

        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            var r = width / 2
            var url = root.shown.toString()
            var image = isImageLoaded(url) ? ctx.createImageData(url) : null
            ctx.beginPath()
            ctx.arc(r, r, r, 0, Math.PI * 2)
            if (!image || image.width <= 0 || image.height <= 0) {
                ctx.fillStyle = RayePalette.nightHigh
                ctx.fill()
                return
            }
            // cover the circle, centred, like PreserveAspectCrop
            var iw = image.width
            var ih = image.height
            var s = Math.max(width / iw, height / ih)
            var dx = (width - iw * s) / 2
            var dy = (height - ih * s) / 2
            ctx.save()
            ctx.translate(dx, dy)
            ctx.scale(s, s)
            ctx.fillStyle = ctx.createPattern(url, "no-repeat")
            ctx.beginPath()
            ctx.arc((r - dx) / s, (r - dy) / s, r / s, 0, Math.PI * 2)
            ctx.fill()
            ctx.restore()
        }
    }
}
