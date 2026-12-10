import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Simplex

// The library: albums, artists or playlists, switched along the top. Albums come first.
Item {
    id: root
    property string section: "albums"
    signal sectionPicked(string name)
    signal albumPicked(int albumId, string title, string artist, int year, string thumb)
    signal artistPicked(int artistId, string name, string thumb)
    signal playlistPicked(int playlistId, string title)

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        PageHeader {
            Layout.fillWidth: true
            title: qsTr("Library")
            canGoBack: false
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 12
            Layout.bottomMargin: 10
            spacing: 6
            Repeater {
                model: [["artists", qsTr("Artists")], ["albums", qsTr("Albums")], ["playlists", qsTr("Playlists")]]
                Button {
                    required property var modelData
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1 // three equal parts
                    horizontalPadding: 4
                    text: modelData[1]
                    highlighted: root.section === modelData[0]
                    onClicked: root.sectionPicked(modelData[0])
                }
            }
        }
        Loader {
            Layout.fillWidth: true
            Layout.fillHeight: true
            sourceComponent: root.section === "artists" ? artists : root.section === "playlists" ? playlists : albums
        }
    }
    Component {
        id: albums
        AlbumsView { onAlbumPicked: (albumId, title, artist, year, thumb) => root.albumPicked(albumId, title, artist, year, thumb) }
    }
    Component {
        id: artists
        ArtistsView { onArtistPicked: (artistId, name, thumb) => root.artistPicked(artistId, name, thumb) }
    }
    Component {
        id: playlists
        PlaylistsView { onPlaylistPicked: (playlistId, title) => root.playlistPicked(playlistId, title) }
    }
}
