import QtQuick
import QtQuick.Controls
import Simplex

// One row of album covers that scrolls sideways, with a heading.
Column {
    id: root
    property alias model: list.model
    property string heading
    signal albumPicked(int albumId, string title, string artist, int year, string thumb)
    spacing: 6
    visible: list.count > 0

    Label {
        text: root.heading
        color: Theme.text
        font.pixelSize: 15
    }
    ListView {
        id: list
        width: root.width
        height: 170
        orientation: ListView.Horizontal
        spacing: 10
        clip: true

        delegate: Item {
            id: cell
            required property int albumId
            required property string title
            required property string artist
            required property int year
            required property string thumb
            width: 128
            height: list.height

            Cover {
                id: cover
                width: 128
                height: 128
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
                text: cell.artist
                color: Theme.subtext
                elide: Text.ElideRight
                font.pixelSize: 11
            }
            TapHandler {
                onTapped: root.albumPicked(cell.albumId, cell.title, cell.artist, cell.year, cell.thumb)
            }
        }
    }
}
