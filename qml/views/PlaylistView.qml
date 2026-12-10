import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Simplex

Item {
    id: root
    property int playlistId
    property string title
    signal back()

    ColumnLayout {
        anchors.fill: parent
        spacing: 6

        PageHeader {
            Layout.fillWidth: true
            title: root.title
            onBack: root.back()
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 4
            spacing: 8
            Button { text: qsTr("Play"); highlighted: true; enabled: list.count > 0; onClicked: Library.playPlaylist(0, false) }
            Button { text: qsTr("Shuffle"); enabled: list.count > 0; onClicked: Library.playPlaylist(0, true) }
            Item { Layout.fillWidth: true }
            IconButton {
                name: "more-vertical"
                size: 20
                onClicked: playlistMenu.popup()
                Menu {
                    id: playlistMenu
                    MenuItem { text: qsTr("Rename…"); onTriggered: rename.open() }
                    MenuItem { text: qsTr("Delete playlist"); onTriggered: confirm.open() }
                }
            }
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.leftMargin: 6
            Layout.rightMargin: 6
            Layout.fillHeight: true
            clip: true
            model: Library.playlistTracks
            ScrollBar.vertical: ScrollBar {}
            moveDisplaced: Transition { NumberAnimation { properties: "y"; duration: 150 } }

            delegate: Item {
                id: row
                required property int index
                required property int trackId
                required property string title
                required property string artist
                required property string duration
                required property string thumb
                width: list.width
                height: 46
                HoverHandler { id: rowHover }

                // The row lifts out of the list while it is dragged by its grip.
                Rectangle {
                    id: content
                    width: row.width
                    height: row.height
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
                                // Rows move as the drag passes them; the server hears once, at the end.
                                onReleased: Library.commitPlaylistMove()
                                onCanceled: Library.commitPlaylistMove()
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
                                color: row.trackId === Playback.trackId ? Theme.accent : Theme.text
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
                            TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: Library.playPlaylist(row.index, false) }
                        }
                        IconButton {
                            name: "close"
                            size: 16
                            color: Theme.subtext
                            onClicked: Library.removeFromPlaylist(row.index)
                        }
                    }
                }

                DropArea {
                    anchors.fill: parent
                    onEntered: drag => {
                        if (drag.source !== row)
                            Library.movePlaylistItem(drag.source.index, row.index)
                    }
                }
            }
        }
    }

    Dialog {
        id: rename
        anchors.centerIn: parent
        width: Math.min(parent.width - 32, 320)
        modal: true
        title: qsTr("Rename playlist")
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAboutToShow: {
            newName.text = root.title
            newName.forceActiveFocus()
        }
        onAccepted: {
            if (newName.text.trim().length === 0)
                return
            Library.renamePlaylist(root.playlistId, newName.text)
            root.title = newName.text.trim()
        }
        TextField {
            id: newName
            width: parent.width
            onAccepted: rename.accept()
        }
    }
    Dialog {
        id: confirm
        anchors.centerIn: parent
        modal: true
        title: qsTr("Delete this playlist?")
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: {
            Library.deletePlaylist(root.playlistId)
            root.back()
        }
    }
}
