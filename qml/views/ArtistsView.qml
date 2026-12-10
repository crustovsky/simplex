import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Simplex

// All artists as a grid of pictures. A part of the Library page.
Item {
    id: root
    signal artistPicked(int artistId, string name, string thumb)

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 4
            Layout.bottomMargin: 8
            spacing: 4
            TextField {
                Layout.fillWidth: true
                placeholderText: qsTr("Filter artists")
                text: Library.filter
                onTextEdited: Library.filter = text
                // Albums and artists share the filter; each page starts without the other's.
                Component.onCompleted: Library.filter = ""
            }
            // A to Z, or lit: Z to A.
            IconButton {
                name: "sort"
                size: 20
                color: Library.artistsDescending ? Theme.accent : Theme.text
                onClicked: Library.artistsDescending = !Library.artistsDescending
            }
        }
        GridView {
            id: grid
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 4
            Layout.rightMargin: 4
            clip: true
            readonly property int columns: Math.max(3, Math.floor(width / 120))
            cellWidth: Math.floor(width / columns)
            cellHeight: cellWidth + 38
            reuseItems: true
            model: Library.artists
            ScrollBar.vertical: ScrollBar {}

            // Said in place of a blank page: nothing matches the filter, or the library is empty.
            Label {
                parent: grid
                anchors.centerIn: parent
                visible: grid.count === 0 && text.length > 0
                text: Library.filter.length > 0 ? qsTr("Nothing matches “%1”").arg(Library.filter)
                                                : Library.empty ? qsTr("This library has no music yet") : ""
                color: Theme.subtext
                font.pixelSize: 13 * Theme.fontScale
            }

            delegate: Item {
                id: cell
                required property int artistId
                required property string title
                required property string thumb
                required property int albums
                width: grid.cellWidth
                height: grid.cellHeight

                Cover {
                    id: picture
                    x: 4
                    y: 4
                    width: parent.width - 8
                    height: width
                    thumb: cell.thumb
                }
                HoverHandler { id: cellHover }
                Marquee {
                    anchors { top: picture.bottom; left: parent.left; right: parent.right; topMargin: 5; leftMargin: 2; rightMargin: 2 }
                    centered: true
                    active: cellHover.hovered
                    pause: 600
                    text: cell.title
                    color: Theme.text
                    font.pixelSize: 12 * Theme.fontScale
                }
                Label {
                    anchors { top: picture.bottom; left: parent.left; right: parent.right; topMargin: 21 }
                    visible: cell.albums > 0
                    text: cell.albums === 1 ? qsTr("1 album") : qsTr("%1 albums").arg(cell.albums)
                    color: Theme.subtext
                    font.pixelSize: 11 * Theme.fontScale
                    horizontalAlignment: Text.AlignHCenter
                }
                TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: root.artistPicked(cell.artistId, cell.title, cell.thumb) }
            }
        }
    }
}
