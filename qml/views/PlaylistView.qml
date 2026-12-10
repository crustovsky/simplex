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
                width: list.width
                height: 44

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
                                color: row.trackId === Playback.trackId ? Theme.accent : Theme.text
                                elide: Text.ElideRight
                            }
                            Label {
                                Layout.fillWidth: true
                                text: row.artist
                                color: Theme.faint
                                font.pixelSize: 11
                                elide: Text.ElideRight
                            }
                            TapHandler { onTapped: Library.playPlaylist(row.index, false) }
                        }
                        Label {
                            text: row.duration
                            color: Theme.faint
                        }
                        ToolButton {
                            text: "✕"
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
