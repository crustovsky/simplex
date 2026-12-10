import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Simplex

// Playlists: make one, or open one.
Item {
    id: root
    signal back()
    signal playlistPicked(int playlistId, string title)

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        PageHeader {
            Layout.fillWidth: true
            title: qsTr("Playlists")
            onBack: root.back()
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 12
            Layout.bottomMargin: 8
            spacing: 8
            TextField {
                id: newName
                Layout.fillWidth: true
                placeholderText: qsTr("New playlist")
                onAccepted: create.clicked()
            }
            Button {
                id: create
                text: qsTr("Create")
                enabled: newName.text.trim().length > 0
                onClicked: {
                    Library.createPlaylist(newName.text)
                    newName.clear()
                }
            }
        }
        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: Library.playlists
            ScrollBar.vertical: ScrollBar {}
            delegate: ListRow {
                required property int playlistId
                required property int count
                required title // from the model, into the row's own properties
                required thumb
                width: list.width
                icon: thumb.length > 0 ? "" : "playlist"
                // Smart playlists come without a count.
                subtitle: count === 0 ? "" : count === 1 ? qsTr("1 track") : qsTr("%1 tracks").arg(count)
                onClicked: root.playlistPicked(playlistId, title)
            }
        }
    }
}
