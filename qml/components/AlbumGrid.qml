import QtQuick
import QtQuick.Controls
import Simplex

// A grid of album covers with title and artist underneath.
GridView {
    id: grid
    signal albumPicked(int albumId, string title, string artist, int year, string thumb)
    property bool showArtist: true

    clip: true
    readonly property int columns: Math.max(2, Math.floor(width / 160))
    cellWidth: Math.floor(width / columns)
    cellHeight: cellWidth + 44
    reuseItems: true
    ScrollBar.vertical: ScrollBar {}

    delegate: Item {
        id: cell
        required property int albumId
        required property string title
        required property string artist
        required property int year
        required property string thumb
        width: grid.cellWidth
        height: grid.cellHeight

        Cover {
            id: cover
            x: 5
            y: 5
            width: parent.width - 10
            height: width
            thumb: cell.thumb
        }
        Label {
            anchors { top: cover.bottom; left: cover.left; right: cover.right; topMargin: 4 }
            text: cell.title
            color: Theme.text
            elide: Text.ElideRight
            font.pixelSize: 12
        }
        Label {
            anchors { top: cover.bottom; left: cover.left; right: cover.right; topMargin: 20 }
            text: grid.showArtist ? cell.artist : (cell.year > 0 ? cell.year : "")
            color: Theme.subtext
            elide: Text.ElideRight
            font.pixelSize: 11
        }
        TapHandler {
            onTapped: grid.albumPicked(cell.albumId, cell.title, cell.artist, cell.year, cell.thumb)
        }
    }
}
