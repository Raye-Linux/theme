// A round account picture. Without a picture (or when it fails to load)
// the Raye default face shows.
// Drawn with a Canvas so the circle is smooth with or without a GPU
// (MultiEffect masks do not draw under the software scene graph).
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

        property string loaded: ""

        function load() {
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
