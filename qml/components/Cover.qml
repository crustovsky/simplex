import QtQuick
import QtQuick.Shapes
import Simplex

// Cover art at display size, with a placeholder that shows at once. The corners are
// really rounded: the picture fills a rounded shape, since a
// rectangle's radius does not clip what is inside it.
Rectangle {
    id: root
    property string thumb
    color: Theme.field
    radius: 4
    readonly property real fillScale: picture.implicitWidth > 0
        ? Math.max(1, width * Theme.pixelRatio / picture.implicitWidth, height * Theme.pixelRatio / picture.implicitHeight) : 1

    Image {
        id: picture
        anchors.fill: parent
        visible: false // drawn by the shape below
        asynchronous: true
        fillMode: Image.PreserveAspectCrop
        // Covers on a hidden tab or a page underneath are let go. Qt keeps the most recent
        // ones around, and the rest come back from the disk cache.
        // Loaded at exactly the pixels it covers. The shape below relies on that, and
        // Screen.devicePixelRatio would be wrong: with fractional scaling it says 2.
        // artBase is read so that the address is worked out again when the server's changes.
        source: root.visible && Library.artBase.length >= 0 ? Library.art(root.thumb, Math.ceil(root.width * Theme.pixelRatio)) : ""
        sourceSize.width: Math.ceil(root.width * Theme.pixelRatio)
        sourceSize.height: Math.ceil(root.height * Theme.pixelRatio)
    }
    Shape {
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        opacity: picture.status === Image.Ready ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 150 } }
        ShapePath {
            strokeColor: "transparent"
            fillItem: picture
            // The fill maps the picture's pixels to the screen's one to one. The server
            // gives no more than 1280, so a larger cover is stretched to fit.
            fillTransform: PlanarTransform.fromScale(root.fillScale, root.fillScale)
            PathRectangle {
                width: root.width
                height: root.height
                radius: Math.min(root.radius, root.width / 2)
            }
        }
    }
}
