import QtQuick
import QtQuick.Controls
import Simplex

// The seek bar, in the cover's accent colour. Follows playback except while dragged.
// When the server has the track's loudness levels it is drawn as a waveform: one bar
// per value, the played part in the accent colour. Without them it is a plain line.
Slider {
    id: root
    from: 0
    to: Math.max(1, Playback.duration)
    value: pressed ? value : Playback.position
    onPressedChanged: if (!pressed) Playback.seek(value)
    readonly property bool wave: Library.levels.length > 0
    implicitHeight: wave ? 36 : 18
    Behavior on implicitHeight { NumberAnimation { duration: 150 } }

    background: Item {
        x: root.leftPadding
        y: root.topPadding
        width: root.availableWidth
        height: root.availableHeight

        Rectangle {
            visible: !root.wave
            y: parent.height / 2 - height / 2
            width: parent.width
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
        // The bars twice: all of them faint, and over that the played part, cut off at
        // the position, in the accent colour. Nothing is bound per bar to the position.
        Repeater {
            model: root.wave ? 2 : 0
            Item {
                id: band
                required property int index
                height: parent.height
                width: index === 0 ? parent.width : root.visualPosition * parent.width
                clip: true
                Row {
                    width: root.availableWidth
                    height: parent.height
                    Repeater {
                        model: Library.levels
                        Item {
                            id: slot
                            required property real modelData
                            width: root.availableWidth / Library.levels.length
                            height: parent.height
                            Rectangle {
                                anchors.centerIn: parent
                                width: Math.max(1, slot.width - 1)
                                height: Math.max(2, slot.modelData * slot.height)
                                radius: width / 2
                                color: band.index === 0 ? Theme.field : Theme.accent
                            }
                        }
                    }
                }
            }
        }
    }
    handle: Rectangle {
        x: root.leftPadding + root.visualPosition * (root.availableWidth - width)
        y: root.topPadding + root.availableHeight / 2 - height / 2
        width: root.wave ? 2 : 12
        height: root.wave ? root.availableHeight : 12
        radius: width / 2
        color: root.wave ? Theme.text : Theme.accent
        visible: root.hovered || root.pressed
    }
}
