import QtQuick
import QtQuick.Controls
import Simplex

// Home: what was played and added last.
Item {
    id: root
    signal albumPicked(int albumId, string title, string artist, int year, string thumb)

    PageHeader {
        id: header
        width: parent.width
        title: Session.libraryTitle || qsTr("Music")
        canGoBack: false
    }
    Label {
        anchors.centerIn: parent
        visible: Library.empty
        text: qsTr("This library has no music yet")
        color: Theme.subtext
        font.pixelSize: 13 * Theme.fontScale
    }
    Flickable {
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom }
        clip: true
        contentHeight: home.height + 12
        Column {
            id: home
            width: parent.width
            spacing: 12
            AlbumRow {
                width: parent.width
                heading: qsTr("Recently played")
                model: Library.recentlyPlayed
                onAlbumPicked: (albumId, title, artist, year, thumb) => root.albumPicked(albumId, title, artist, year, thumb)
            }
            AlbumRow {
                width: parent.width
                heading: qsTr("Recently added")
                model: Library.recentlyAdded
                onAlbumPicked: (albumId, title, artist, year, thumb) => root.albumPicked(albumId, title, artist, year, thumb)
            }
        }
    }
}
