import QtQuick
import Simplex

// Cover art at display size, with a placeholder that shows at once.
Rectangle {
    id: root
    property string thumb
    color: Theme.field
    radius: 4

    Image {
        anchors.fill: parent
        asynchronous: true
        fillMode: Image.PreserveAspectCrop
        // Covers on a hidden tab or a page underneath are let go. Qt keeps the most recent
        // ones around, and the rest come back from the disk cache.
        source: root.visible ? Library.art(root.thumb, Math.ceil(root.width * Screen.devicePixelRatio)) : ""
        sourceSize.width: Math.ceil(root.width * Screen.devicePixelRatio)
        sourceSize.height: Math.ceil(root.height * Screen.devicePixelRatio)
        opacity: status === Image.Ready ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 150 } }
    }
}
