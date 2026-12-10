import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Simplex

// Search across artists, albums and tracks, on the server.
Item {
    id: root
    signal albumPicked(int albumId, string title, string artist, int year, string thumb)
    signal artistPicked(int artistId, string name, string thumb)

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        PageHeader {
            Layout.fillWidth: true
            title: qsTr("Search")
            canGoBack: false
        }
        TextField {
            id: field
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 12
            Layout.bottomMargin: 4
            leftPadding: 38
            placeholderText: qsTr("Search…")
            text: Library.query
            onTextEdited: Library.query = text
            Icon {
                x: 12
                anchors.verticalCenter: parent.verticalCenter
                name: "search"
                size: 18
                color: Theme.subtext
            }
            Component.onCompleted: forceActiveFocus()
        }
        ListView {
            id: results
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: Library.results
            ScrollBar.vertical: ScrollBar {}
            section.property: "section"
            section.delegate: Item {
                required property string section
                width: results.width
                height: 40
                SectionHeader {
                    anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: 12; rightMargin: 12; bottomMargin: 4 }
                    text: parent.section
                }
            }
            delegate: ListRow {
                id: hit
                required property int index
                required property int kind
                required property int itemId
                required property int year
                required title // from the model, into the row's own properties
                required subtitle
                required thumb
                width: results.width
                round: kind === 0
                trailing: kind === 2 ? "" : "forward"
                onClicked: {
                    if (kind === 0)
                        root.artistPicked(itemId, title, thumb)
                    else if (kind === 1)
                        root.albumPicked(itemId, title, subtitle, year, thumb)
                    else
                        Library.playResult(index)
                }
            }
        }
    }
}
