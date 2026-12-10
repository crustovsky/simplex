import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Simplex

// The expanded player: large art, then the track, then the controls. The queue can
// take the art's place.
Item {
    id: root
    objectName: "nowPlaying"
    signal closeRequested()
    property bool showQueue: false

    function time(seconds) {
        const s = Math.max(0, Math.round(seconds))
        return Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0")
    }

    Backdrop { anchors.fill: parent }
    // Nothing underneath reacts while this is open.
    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onWheel: wheel => wheel.accepted = true }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        anchors.topMargin: 2
        spacing: 4

        // A handle to close it with.
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 16
            Rectangle {
                anchors.centerIn: parent
                width: 34
                height: 4
                radius: 2
                color: Theme.text
                opacity: handle.hovered ? 0.6 : 0.3
            }
            HoverHandler { id: handle; cursorShape: Qt.PointingHandCursor }
            TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: root.closeRequested() }
        }

        // Large art, or the queue.
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            Cover {
                anchors.centerIn: parent
                width: Math.min(parent.width, parent.height)
                height: width
                radius: 6
                thumb: Playback.thumb
                visible: !root.showQueue
            }

            ListView {
                id: list
                anchors.fill: parent
                visible: root.showQueue
                clip: true
                model: Playback.queue
                ScrollBar.vertical: ScrollBar {}
                moveDisplaced: Transition { NumberAnimation { properties: "y"; duration: 150 } }

                delegate: Item {
                    id: row
                    required property int index
                    required property string title
                    required property string artist
                    required property string duration
                    required property string thumb
                    required property bool current
                    width: list.width
                    height: 46
                    HoverHandler { id: rowHover }

                    // The row lifts out of the list while it is dragged by its grip.
                    Rectangle {
                        id: content
                        width: row.width
                        height: row.height
                        radius: 4
                        color: grip.pressed ? Theme.pressed : "transparent"
                        Drag.active: grip.pressed
                        Drag.source: row
                        Drag.hotSpot.y: height / 2
                        states: State {
                            when: grip.pressed
                            ParentChange { target: content; parent: list }
                        }

                        RowLayout {
                            anchors.fill: parent
                            spacing: 6
                            Item {
                                Layout.preferredWidth: 26
                                Layout.fillHeight: true
                                Icon { anchors.centerIn: parent; name: "grip"; size: 16; color: Theme.faint }
                                MouseArea {
                                    id: grip
                                    anchors.fill: parent
                                    cursorShape: Qt.SizeVerCursor
                                    drag.target: content
                                    drag.axis: Drag.YAxis
                                }
                            }
                            Cover {
                                Layout.preferredWidth: 38
                                Layout.preferredHeight: 38
                                radius: 3
                                thumb: row.thumb
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 1
                                Marquee {
                                    Layout.fillWidth: true
                                    active: rowHover.hovered
                                    pause: 600
                                    text: row.title
                                    color: row.current ? Theme.accent : Theme.text
                                    font.pixelSize: 14
                                }
                                Marquee {
                                    Layout.fillWidth: true
                                    active: rowHover.hovered
                                    pause: 600
                                    text: row.artist + " · " + row.duration
                                    color: Theme.subtext
                                    font.pixelSize: 12
                                }
                                TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: Playback.playAt(row.index) }
                            }
                            IconButton {
                                name: "close"
                                size: 16
                                color: Theme.subtext
                                visible: !row.current
                                onClicked: Playback.remove(row.index)
                            }
                        }
                    }

                    DropArea {
                        anchors.fill: parent
                        onEntered: drag => {
                            if (drag.source !== row)
                                Playback.move(drag.source.index, row.index)
                        }
                    }
                }
            }
        }

        // Elapsed, the bar, and the length, on one line.
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 6
            spacing: 8
            Label {
                Layout.preferredWidth: 34
                text: root.time(seek.pressed ? seek.value : Playback.position)
                color: Theme.text
                font.pixelSize: 11
            }
            SeekBar {
                id: seek
                Layout.fillWidth: true
            }
            Label {
                Layout.preferredWidth: 34
                text: root.time(Playback.duration)
                color: Theme.text
                font.pixelSize: 11
                horizontalAlignment: Text.AlignRight
            }
        }

        // Artist, title, album. Lines that are too long scroll instead of being cut off.
        Marquee {
            Layout.fillWidth: true
            Layout.topMargin: 4
            centered: true
            text: Playback.artist
            color: Theme.text
            font.pixelSize: 14
        }
        Marquee {
            Layout.fillWidth: true
            centered: true
            text: Playback.failed ? qsTr("Could not play. Press play to try again.")
                                 : Playback.buffering ? qsTr("Buffering…") : Playback.title
            color: Theme.text
            font.pixelSize: 15
            font.weight: Font.Bold
        }
        Marquee {
            Layout.fillWidth: true
            centered: true
            text: Playback.album
            color: Theme.subtext
            font.pixelSize: 14
        }
        Label {
            Layout.fillWidth: true
            Layout.topMargin: 2
            text: Playback.format
            color: Theme.faint
            font.pixelSize: 11
            font.letterSpacing: 0.5
            horizontalAlignment: Text.AlignHCenter
        }

        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 2
            spacing: 34
            IconButton { name: "previous"; size: 28; onClicked: Playback.previous() }
            IconButton { name: Playback.paused ? "play" : "pause"; size: 34; onClicked: Playback.toggle() }
            IconButton { name: "next"; size: 28; onClicked: Playback.next() }
        }

        // The quieter controls along the bottom edge.
        RowLayout {
            Layout.fillWidth: true
            spacing: 2
            IconButton {
                name: "queue"
                size: 20
                dim: !root.showQueue
                onClicked: root.showQueue = !root.showQueue
            }
            IconButton {
                name: "shuffle"
                size: 20
                dim: !Playback.shuffled
                onClicked: Playback.shuffled = !Playback.shuffled
            }
            Item { Layout.fillWidth: true }
            IconButton {
                name: Playback.repeat === 2 ? "repeat-one" : "repeat"
                size: 20
                dim: Playback.repeat === 0
                onClicked: Playback.repeat = (Playback.repeat + 1) % 3
            }
        }
    }
}
