import QtQuick
import QtQuick.Controls
import Simplex

// One row of album covers that scrolls sideways, under a heading.
Column {
    id: root
    property alias model: list.model
    property string heading
    signal albumPicked(int albumId, string title, string artist, int year, string thumb)
    spacing: 8
    visible: list.count > 0

    SectionHeader {
        x: 12
        width: root.width - 24
        text: root.heading
    }
    ListView {
        id: list
        width: root.width
        height: Theme.coverSize - 4 + Math.round(40 * Theme.fontScale)
        orientation: ListView.Horizontal
        spacing: 8
        leftMargin: 10
        rightMargin: 10
        clip: true

        delegate: Item {
            id: cell
            required property int albumId
            required property string title
            required property string artist
            required property int year
            required property string thumb
            width: Theme.coverSize - 4
            height: list.height
            HoverHandler { id: cellHover }

            Cover {
                id: cover
                width: Theme.coverSize - 4
                height: Theme.coverSize - 4
                thumb: cell.thumb
            }
            Marquee {
                anchors { top: cover.bottom; left: cover.left; right: cover.right; topMargin: 5 }
                active: cellHover.hovered
                pause: 600
                text: cell.title
                color: Theme.text
                font.pixelSize: 12 * Theme.fontScale
            }
            Marquee {
                anchors { top: cover.bottom; left: cover.left; right: cover.right; topMargin: 21 }
                active: cellHover.hovered
                pause: 600
                text: cell.artist
                color: Theme.subtext
                font.pixelSize: 11 * Theme.fontScale
            }
            TapHandler {
                gesturePolicy: TapHandler.ReleaseWithinBounds
                onTapped: root.albumPicked(cell.albumId, cell.title, cell.artist, cell.year, cell.thumb)
            }
        }
    }
}
