import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Simplex

Item {
    id: root
    signal albumPicked(int albumId, string title, string artist, int year, string thumb)

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 10

        RowLayout {
            spacing: 8
            TextField {
                Layout.fillWidth: true
                placeholderText: qsTr("Filter albums")
                onTextChanged: Library.filter = text
            }
            ComboBox {
                model: [qsTr("Date added"), qsTr("Year"), qsTr("Artist"), qsTr("Title")]
                currentIndex: Library.sort
                onActivated: index => Library.sort = index
            }
        }

        GridView {
            id: grid
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            readonly property int columns: Math.max(2, Math.floor(width / 160))
            cellWidth: Math.floor(width / columns)
            cellHeight: cellWidth + 44
            model: Library.albums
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
                    color: "white"
                    elide: Text.ElideRight
                    font.pixelSize: 12
                }
                Label {
                    anchors { top: cover.bottom; left: cover.left; right: cover.right; topMargin: 20 }
                    text: cell.artist
                    color: "#a0a0a0"
                    elide: Text.ElideRight
                    font.pixelSize: 11
                }
                TapHandler {
                    onTapped: root.albumPicked(cell.albumId, cell.title, cell.artist, cell.year, cell.thumb)
                }
            }
        }
    }
}
