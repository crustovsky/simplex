import QtQuick
import Simplex

// The blurred cover behind everything: a 16x16 copy of it stretched over the area,
// which the GPU smooths for free, under a scrim in the theme's colour.
Item {
    id: root
    property string thumb

    Rectangle {
        anchors.fill: parent
        color: Theme.window
    }
    Image {
        anchors.fill: parent
        asynchronous: true
        smooth: true
        fillMode: Image.PreserveAspectCrop
        source: Library.tinyArt(root.thumb)
        sourceSize: Qt.size(16, 16)
        opacity: status === Image.Ready ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 250 } }
    }
    Rectangle {
        anchors.fill: parent
        color: Theme.scrim
    }
}
