import QtQuick
import Simplex

// The blurred cover behind everything. The blur is made once per cover in C++ (a
// 128x128 image); here it is only stretched, cross-faded when the cover changes,
// and covered with a scrim and a little grain against banding.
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

    Rectangle {
        anchors.fill: parent
        color: Theme.scrim
    }
    Image {
        anchors.fill: parent
        source: "image://backdrop/noise"
        fillMode: Image.Tile
        smooth: false
        opacity: 0.035
    }
}
