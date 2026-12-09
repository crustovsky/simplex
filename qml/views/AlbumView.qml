import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Simplex

Item {
    id: root
    property int albumId
    property string title
    property string artist
    property int year
    property string thumb
    signal back()

    ListView {
        id: list
        anchors.fill: parent
        anchors.margins: 12
        clip: true
        model: Library.tracks
        ScrollBar.vertical: ScrollBar {}

        header: ColumnLayout {
            width: list.width
            spacing: 6

            Button {
                text: qsTr("‹ Back")
                flat: true
                onClicked: root.back()
            }
            Cover {
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: Math.min(list.width, 300)
                Layout.preferredHeight: Layout.preferredWidth
                thumb: root.thumb
            }
            Label {
                Layout.fillWidth: true
                text: root.title
                color: Theme.text
                font.pixelSize: 20
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter
            }
            Label {
                Layout.fillWidth: true
                text: root.year > 0 ? root.artist + " · " + root.year : root.artist
                color: Theme.subtext
                horizontalAlignment: Text.AlignHCenter
            }
            // Two buttons for what an album is for, and the rest behind "more".
            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 4
                Layout.bottomMargin: 10
                spacing: 8
                Button {
                    text: "▶  " + qsTr("Play")
                    highlighted: true
                    onClicked: Library.playAlbum(false)
                }
                Button {
                    text: "⇄  " + qsTr("Shuffle")
                    onClicked: Library.playAlbum(true)
                }
                ToolButton {
                    text: "⋯"
                    font.pixelSize: 18
                    onClicked: albumMenu.popup()
                }
            }
        }

        section.property: "disc"
        section.delegate: Label {
            required property string section
            visible: Library.discCount > 1
            height: visible ? implicitHeight : 0
            text: qsTr("Disc %1").arg(section)
            color: Theme.subtext
            topPadding: 10
            bottomPadding: 4
        }

        delegate: Item {
            id: row
            required property int index
            required property int number
            required property int trackId
            required property string title
            required property string duration
            width: list.width
            height: 36

            RowLayout {
                anchors.fill: parent
                spacing: 10
                Label {
                    Layout.preferredWidth: 22
                    text: row.number
                    color: Theme.faint
                    horizontalAlignment: Text.AlignRight
                }
                Label {
                    Layout.fillWidth: true
                    text: row.title
                    color: row.trackId === Playback.trackId ? Theme.accent : Theme.text
                    elide: Text.ElideRight
                }
                Label {
                    text: row.duration
                    color: Theme.faint
                }
            }
            TapHandler { onTapped: Library.playTrack(row.index) }
            TapHandler {
                acceptedButtons: Qt.RightButton
                onTapped: {
                    trackMenu.row = row.index
                    trackMenu.popup()
                }
            }
        }
    }

    // One menu for all rows, told which row it was opened on.
    Menu {
        id: trackMenu
        property int row: -1
        MenuItem { text: qsTr("Play next"); onTriggered: Library.queueTrack(trackMenu.row, true) }
        MenuItem { text: qsTr("Add to queue"); onTriggered: Library.queueTrack(trackMenu.row, false) }
        MenuItem {
            text: qsTr("Add to playlist…")
            onTriggered: {
                playlistMenu.row = trackMenu.row
                playlistMenu.popup()
            }
        }
    }
    Menu {
        id: albumMenu
        MenuItem { text: qsTr("Play next"); onTriggered: Library.queueAlbum(true) }
        MenuItem { text: qsTr("Add to queue"); onTriggered: Library.queueAlbum(false) }
        MenuItem {
            text: qsTr("Add to playlist…")
            onTriggered: {
                playlistMenu.row = -1 // the whole album
                playlistMenu.popup()
            }
        }
    }
    Menu {
        id: playlistMenu
        property int row: -1 // a track row, or -1 for the whole album
        title: qsTr("Add to playlist")
        Repeater {
            model: Library.playlists
            MenuItem {
                required property int playlistId
                required property string title
                text: title
                onTriggered: playlistMenu.row < 0 ? Library.addAlbumToPlaylist(playlistId)
                                                  : Library.addTrackToPlaylist(playlistId, playlistMenu.row)
            }
        }
    }
}
