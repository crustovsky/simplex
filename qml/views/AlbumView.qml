import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Simplex

// An album: its cover and what to do with it, then the tracks.
Item {
    id: root
    property int albumId
    property string title
    property string artist
    property int year
    property string thumb
    signal back()

    PageHeader {
        id: header
        width: parent.width
        title: root.title
        onBack: root.back()
    }
    // The pages share one track list: coming back to this one, it is this album's again.
    StackView.onActivating: Library.openAlbum(albumId)
    ListView {
        id: list
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom }
        clip: true
        model: Library.tracks
        ScrollBar.vertical: ScrollBar {}

        header: Item {
            width: list.width
            height: art.height + 58

            Cover {
                id: art
                x: 12
                width: Math.min(Math.round(list.width * 0.5), 260)
                height: width
                thumb: root.thumb
            }
            Column {
                anchors { left: art.right; leftMargin: 14; right: parent.right; rightMargin: 12; top: art.top }
                spacing: 2
                // The artist's name leads to the artist.
                Marquee {
                    width: parent.width
                    text: root.artist
                    color: artistHover.hovered ? Theme.accent : Theme.text
                    font.pixelSize: 14 * Theme.fontScale
                    HoverHandler { id: artistHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: Library.showArtistOfAlbum(root.albumId) }
                }
                Label {
                    visible: root.year > 0
                    text: root.year
                    color: Theme.subtext
                    font.pixelSize: 13 * Theme.fontScale
                }
            }
            // Play is the one big button; shuffle and the rest sit under it.
            Rectangle {
                id: play
                anchors { right: parent.right; rightMargin: 34; bottom: actions.top; bottomMargin: 2 }
                width: 46
                height: 46
                radius: 23
                color: playTap.pressed ? Theme.pressed : Theme.navigation
                Icon { anchors.centerIn: parent; anchors.horizontalCenterOffset: 1; name: "play"; size: 22 }
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                TapHandler { id: playTap; gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: Library.playAlbum(false) }
            }
            Row {
                id: actions
                anchors { right: parent.right; rightMargin: 6; bottom: art.bottom; bottomMargin: -8 }
                IconButton { name: "shuffle"; size: 20; onClicked: Library.playAlbum(true) }
                IconButton { name: "more-vertical"; size: 20; onClicked: albumMenu.popup() }
            }
            SectionHeader {
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: 12; rightMargin: 12; bottomMargin: 8 }
                note: Library.albumSummary
            }
        }

        section.property: "disc"
        // Disc headings, only when the album has more than one disc.
        section.delegate: Item {
            id: disc
            required property string section
            width: list.width
            height: Library.discCount > 1 ? 32 : 0
            Label {
                x: 14
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 4
                visible: Library.discCount > 1
                text: qsTr("Disc %1").arg(disc.section)
                color: Theme.subtext
                font.pixelSize: 12 * Theme.fontScale
            }
        }

        delegate: Item {
            id: row
            required property int index
            required property int number
            required property int trackId
            required property string title
            required property string duration
            width: list.width
            height: 48

            Rectangle {
                anchors.fill: parent
                color: Theme.text
                opacity: hover.hovered ? 0.05 : 0
            }
            Label {
                id: position
                x: 8
                width: 26
                anchors.top: name.top
                text: row.number
                color: Theme.subtext
                font.pixelSize: 13 * Theme.fontScale
                horizontalAlignment: Text.AlignRight
            }
            Marquee {
                id: name
                anchors { left: position.right; leftMargin: 10; right: more.left; top: parent.top; topMargin: 7 }
                active: hover.hovered
                pause: 600
                text: row.title
                color: row.trackId === Playback.trackId ? Theme.accent : Theme.text
                font.pixelSize: 14 * Theme.fontScale
            }
            Label {
                anchors { left: name.left; top: name.bottom; topMargin: 1 }
                text: row.duration
                color: Theme.subtext
                font.pixelSize: 12 * Theme.fontScale
            }
            HoverHandler { id: hover }
            TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: Library.playTrack(row.index) }
            TapHandler {
                gesturePolicy: TapHandler.ReleaseWithinBounds
                acceptedButtons: Qt.RightButton
                onTapped: more.clicked()
            }
            IconButton {
                id: more
                anchors { right: parent.right; rightMargin: 4; verticalCenter: parent.verticalCenter }
                name: "more-vertical"
                size: 18
                color: Theme.subtext
                onClicked: {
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
