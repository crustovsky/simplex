import QtQuick
import QtQuick.Controls
import Simplex

// An artist: a round picture, then the albums as a list with their years.
Item {
    id: root
    property int artistId
    property string name
    property string thumb
    signal back()
    signal albumPicked(int albumId, string title, string artist, int year, string thumb)

    // Coming back from an album, the list must be this artist's again.
    StackView.onActivating: Library.openArtist(artistId)

    PageHeader {
        id: header
        width: parent.width
        title: root.name
        onBack: root.back()
    }
    ListView {
        id: list
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom }
        clip: true
        model: Library.artistAlbums
        ScrollBar.vertical: ScrollBar {}

        header: Item {
            width: list.width
            height: picture.height + 10
            Cover {
                id: picture
                x: 12
                width: Math.min(Math.round(list.width * 0.46), 240)
                height: width
                thumb: root.thumb
            }
        }
        // Grouped by the sort of release, in the model's order: albums first.
        section.property: "kind"
        section.delegate: Item {
            required property string section
            width: list.width
            height: 42
            SectionHeader {
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: 12; rightMargin: 12; bottomMargin: 6 }
                text: [qsTr("Albums"), qsTr("EPs"), qsTr("Singles"), qsTr("Live"), qsTr("Compilations")][Number(parent.section)]
            }
        }
        delegate: ListRow {
            required property int albumId
            required property string artist
            required property int year
            required property bool tidal
            required title // from the model, into the row's own properties
            required thumb
            width: list.width
            subtitle: (year > 0 ? year : "") + (tidal ? (year > 0 ? " · " : "") + "Tidal" : "")
            trailing: ""
            onClicked: root.albumPicked(albumId, title, artist, year, thumb)
        }
    }
}
