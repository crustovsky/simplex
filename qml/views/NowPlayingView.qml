import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Simplex

// The expanded player: large art and the controls, or the queue in place of the art.
Item {
    id: root
    signal closeRequested()
    property bool showQueue: false

    function time(seconds) {
        const s = Math.max(0, Math.round(seconds))
        return Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0")
    }

    Backdrop {
        anchors.fill: parent
        thumb: Playback.thumb
    }
    // Nothing underneath reacts while this is open.
    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onWheel: wheel => wheel.accepted = true }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 10

        RowLayout {
            ToolButton {
                text: "⌄"
                font.pixelSize: 18
                onClicked: root.closeRequested()
            }
            Item { Layout.fillWidth: true }
            Button {
                text: qsTr("Queue")
                checkable: true
                checked: root.showQueue
                onClicked: root.showQueue = checked
            }
        }

        // Large art, or the queue.
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            Cover {
                anchors.centerIn: parent
                width: Math.min(parent.width, parent.height)
                height: width
                radius: 8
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
                    required property bool current
                    width: list.width
                    height: 44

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
                            spacing: 8
                            Label {
                                Layout.preferredWidth: 28
                                Layout.fillHeight: true
                                text: "≡"
                                color: Theme.faint
                                font.pixelSize: 18
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                                MouseArea {
                                    id: grip
                                    anchors.fill: parent
                                    cursorShape: Qt.SizeVerCursor
                                    drag.target: content
                                    drag.axis: Drag.YAxis
                                }
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 0
                                Label {
                                    Layout.fillWidth: true
                                    text: row.title
                                    color: row.current ? Theme.accent : Theme.text
                                    elide: Text.ElideRight
                                }
                                Label {
                                    Layout.fillWidth: true
                                    text: row.artist
                                    color: Theme.faint
                                    font.pixelSize: 11
                                    elide: Text.ElideRight
                                }
                                TapHandler { onTapped: Playback.playAt(row.index) }
                            }
                            Label {
                                text: row.duration
                                color: Theme.faint
                            }
                            ToolButton {
                                text: "✕"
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

        Label {
            Layout.fillWidth: true
            text: Playback.failed ? qsTr("Could not play. Press play to try again.") : Playback.title
            color: Theme.text
            font.pixelSize: 20
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
        }
        Label {
            Layout.fillWidth: true
            text: Playback.artist + (Playback.album ? " · " + Playback.album : "")
            color: Theme.subtext
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
        }

        SeekBar {
            id: seek
            Layout.fillWidth: true
        }
        RowLayout {
            Label {
                text: root.time(seek.pressed ? seek.value : Playback.position)
                color: Theme.faint
                font.pixelSize: 11
            }
            Item { Layout.fillWidth: true }
            Label {
                text: Playback.buffering ? qsTr("Buffering…") : root.time(Playback.duration)
                color: Theme.faint
                font.pixelSize: 11
            }
        }

        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: 14
            ToolButton {
                text: "⇄"
                font.pixelSize: 18
                opacity: Playback.shuffled ? 1 : 0.4
                onClicked: Playback.shuffled = !Playback.shuffled
            }
            ToolButton { text: "⏮"; font.pixelSize: 20; onClicked: Playback.previous() }
            RoundButton {
                implicitWidth: 56
                implicitHeight: 56
                text: Playback.paused ? "▶" : "⏸"
                font.pixelSize: 22
                palette.button: Theme.accent
                palette.buttonText: Theme.onAccent
                onClicked: Playback.toggle()
            }
            ToolButton { text: "⏭"; font.pixelSize: 20; onClicked: Playback.next() }
            ToolButton {
                text: Playback.repeat === 2 ? "↻¹" : "↻"
                font.pixelSize: 18
                opacity: Playback.repeat > 0 ? 1 : 0.4
                onClicked: Playback.repeat = (Playback.repeat + 1) % 3
            }
        }
    }
}
