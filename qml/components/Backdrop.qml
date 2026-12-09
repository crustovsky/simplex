import QtQuick
import Simplex

// The blurred cover behind everything. The image is made once per cover in C++, with
// the scrim and the dithering already in it; here it is only stretched, and
// cross-faded when the cover changes. Nothing translucent goes over it: blending on
// the GPU rounds to 8 bits again and brings the bands back.
Item {
    id: root

    Rectangle {
        anchors.fill: parent
        color: Theme.window
    }

    // Two layers: the new backdrop fades in over the old one.
    property bool flip: false
    Image {
        id: first
        anchors.fill: parent
        smooth: true
        cache: false
        fillMode: Image.PreserveAspectCrop
        opacity: root.flip ? 0 : 1
        Behavior on opacity { NumberAnimation { duration: 300 } }
    }
    Image {
        id: second
        anchors.fill: parent
        smooth: true
        cache: false
        fillMode: Image.PreserveAspectCrop
        opacity: root.flip ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 300 } }
    }
    function show(url) {
        if (root.flip)
            first.source = url
        else
            second.source = url
        root.flip = !root.flip
    }
    Connections {
        target: Theme
        function onBackdropChanged() { root.show(Theme.backdrop) }
    }
    Component.onCompleted: first.source = Theme.backdrop
}
