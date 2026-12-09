import QtQuick
import QtQuick.Controls
import Simplex

// The seek bar, in the cover's accent colour. Follows playback except while dragged.
Slider {
    id: root
    from: 0
    to: Math.max(1, Playback.duration)
    value: pressed ? value : Playback.position
    onPressedChanged: if (!pressed) Playback.seek(value)
    implicitHeight: 18

    background: Rectangle {
        x: root.leftPadding
        y: root.topPadding + root.availableHeight / 2 - height / 2
        width: root.availableWidth
        height: 4
        radius: 2
        color: Theme.field
        Rectangle {
            width: root.visualPosition * parent.width
            height: parent.height
            radius: 2
            color: Theme.accent
        }
    }
    handle: Rectangle {
        x: root.leftPadding + root.visualPosition * (root.availableWidth - width)
        y: root.topPadding + root.availableHeight / 2 - height / 2
        width: 12
        height: 12
        radius: 6
        color: Theme.accent
        visible: root.hovered || root.pressed
    }
}
