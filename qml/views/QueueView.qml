import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Simplex

// The expanded player: what is playing, shuffle and repeat, and the queue.
Rectangle {
    id: root
    color: "#141414"
    signal closeRequested()

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        RowLayout {
            spacing: 12
            Cover {
                Layout.preferredWidth: 96
                Layout.preferredHeight: 96
                thumb: Playback.thumb
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Label {
                    Layout.fillWidth: true
                    text: Playback.title
                    color: "white"
                    font.pixelSize: 17
                    elide: Text.ElideRight
                }
                Label {
                    Layout.fillWidth: true
                    text: Playback.artist
                    color: "#a0a0a0"
                    elide: Text.ElideRight
                }
                Label {
                    Layout.fillWidth: true
                    text: Playback.album
                    color: "#808080"
                    font.pixelSize: 11
                    elide: Text.ElideRight
                }
                RowLayout {
                    spacing: 4
                    Button {
                        text: qsTr("Shuffle")
                        checkable: true
                        checked: Playback.shuffled
                        onClicked: Playback.shuffled = checked
                    }
                    Button {
                        text: [qsTr("Repeat off"), qsTr("Repeat all"), qsTr("Repeat one")][Playback.repeat]
                        onClicked: Playback.repeat = (Playback.repeat + 1) % 3
                    }
                }
            }
            ToolButton {
                Layout.alignment: Qt.AlignTop
                text: "⌄"
                font.pixelSize: 18
                onClicked: root.closeRequested()
            }
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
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
                    color: grip.pressed ? "#2a2a2a" : "transparent"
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
                            color: "#808080"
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
                                color: row.current ? "#8ab4f8" : "white"
                                elide: Text.ElideRight
                            }
                            Label {
                                Layout.fillWidth: true
                                text: row.artist
                                color: "#808080"
                                font.pixelSize: 11
                                elide: Text.ElideRight
                            }
                            TapHandler { onTapped: Playback.playAt(row.index) }
                        }
                        Label {
                            text: row.duration
                            color: "#808080"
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
}
