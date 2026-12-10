import QtQuick
import QtQuick.Controls
import QtQuick.Shapes
import Simplex

// The seek bar, in the cover's accent colour. Follows playback except while dragged.
// When the server has the track's loudness levels it is drawn as a waveform: a filled
// outline, the played part in the accent colour. Without them it is a plain line.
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
        id: groove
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
        // The outline twice, as one filled shape mirrored about the middle: all of it
        // faint, and over that the played part, cut off at the position, in the accent
        // colour. A thin line runs through the middle, so silence is still a line.
        Repeater {
            model: root.wave ? 2 : 0
            Item {
                id: band
                required property int index
                readonly property color tone: index === 0 ? Theme.faint : Theme.accent
                height: groove.height
                width: index === 0 ? groove.width : root.visualPosition * groove.width
                clip: true
                Shape {
                    id: outline
                    width: root.availableWidth
                    height: parent.height
                    preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        strokeColor: "transparent"
                        fillColor: band.tone
                        PathPolyline {
                            path: {
                                const levels = Library.levels, n = levels.length
                                const w = outline.width, mid = outline.height / 2, top = [], bottom = []
                                for (let i = 0; i < n; ++i) {
                                    const x = n > 1 ? i * w / (n - 1) : 0, half = levels[i] * mid
                                    top.push(Qt.point(x, mid - half))
                                    bottom.unshift(Qt.point(x, mid + half))
                                }
                                return n > 0 ? top.concat(bottom, [top[0]]) : []
                            }
                        }
                    }
                }
                Rectangle {
                    y: parent.height / 2 - 1
                    width: root.availableWidth
                    height: 2
                    radius: 1
                    color: band.tone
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
