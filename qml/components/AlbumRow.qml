import QtQuick
import QtQuick.Controls
import Simplex

// One row of album covers that scrolls sideways, under a heading.
Column {
    id: root
    property alias model: list.model
    property string heading
    signal albumPicked(int albumId, string title, string artist, int year, string thumb)
    spacing: 10
    visible: list.count > 0

    SectionHeader {
        x: 12
        width: root.width - 24
        text: root.heading
    }
    ListView {
        id: list
        width: root.width
        height: 164
        orientation: ListView.Horizontal
        spacing: 12
        leftMargin: 12
        rightMargin: 12
        clip: true

        delegate: Item {
            id: cell
            required property int albumId
            required property string title
            required property string artist
            required property int year
            required property string thumb
            width: 120
            height: list.height

            Cover {
                id: cover
                width: 120
                height: 120
                thumb: cell.thumb
            }
            Label {
                anchors { top: cover.bottom; left: cover.left; right: cover.right; topMargin: 6 }
                text: cell.title
                color: Theme.text
                elide: Text.ElideRight
                font.pixelSize: 13
            }
            Label {
                anchors { top: cover.bottom; left: cover.left; right: cover.right; topMargin: 24 }
                text: cell.artist
                color: Theme.subtext
                elide: Text.ElideRight
                font.pixelSize: 12
            }
            TapHandler {
                onTapped: root.albumPicked(cell.albumId, cell.title, cell.artist, cell.year, cell.thumb)
            }
        }
    }
}
