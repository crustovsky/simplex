import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Simplex

Item {
    id: root
    property int artistId
    property string name
    signal back()
    signal albumPicked(int albumId, string title, string artist, int year, string thumb)

    // Coming back from an album, the list must be this artist's again.
    StackView.onActivating: Library.openArtist(artistId)

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 6

        Button {
            text: qsTr("‹ Back")
            flat: true
            onClicked: root.back()
        }
        Label {
            Layout.fillWidth: true
            text: root.name
            color: Theme.text
            font.pixelSize: 22
            elide: Text.ElideRight
        }
        AlbumGrid {
            Layout.fillWidth: true
            Layout.fillHeight: true
            model: Library.artistAlbums
            showArtist: false
            onAlbumPicked: (albumId, title, artist, year, thumb) => root.albumPicked(albumId, title, artist, year, thumb)
        }
    }
}
