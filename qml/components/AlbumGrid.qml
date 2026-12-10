import QtQuick
import QtQuick.Controls
import Simplex

// A grid of album covers with title and artist underneath.
GridView {
    id: grid
    signal albumPicked(int albumId, string title, string artist, int year, string thumb)
    property bool showArtist: true

    clip: true
    readonly property int columns: Math.max(3, Math.floor(width / 110))
    cellWidth: Math.floor(width / columns)
    cellHeight: cellWidth + 38
    reuseItems: true
    ScrollBar.vertical: ScrollBar {}

    // Said in place of a blank page: nothing matches the filter, or the library is empty.
    Label {
        parent: grid
        anchors.centerIn: parent
        visible: grid.count === 0 && text.length > 0
        text: Library.filter.length > 0 ? qsTr("Nothing matches “%1”").arg(Library.filter)
                                        : Library.empty ? qsTr("This library has no music yet") : ""
        color: Theme.subtext
        font.pixelSize: 13
    }

    delegate: Item {
        id: cell
        required property int albumId
        required property string title
        required property string artist
        required property int year
        required property string thumb
        width: grid.cellWidth
        height: grid.cellHeight
        HoverHandler { id: cellHover }

        Cover {
            id: cover
            x: 3
            y: 3
            width: parent.width - 6
            height: width
            thumb: cell.thumb
        }
        Marquee {
            anchors { top: cover.bottom; left: cover.left; right: cover.right; topMargin: 4 }
            active: cellHover.hovered
            pause: 600
            text: cell.title
            color: Theme.text
            font.pixelSize: 12
        }
        Marquee {
            anchors { top: cover.bottom; left: cover.left; right: cover.right; topMargin: 19 }
            active: cellHover.hovered
            pause: 600
            text: grid.showArtist ? cell.artist : (cell.year > 0 ? cell.year : "")
            color: Theme.subtext
            font.pixelSize: 11
        }
        TapHandler {
            gesturePolicy: TapHandler.ReleaseWithinBounds
            onTapped: grid.albumPicked(cell.albumId, cell.title, cell.artist, cell.year, cell.thumb)
        }
    }
}
