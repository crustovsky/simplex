import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Simplex

Item {
    id: root
    property int albumId
    property string title
    property string artist
    property int year
    property string thumb
    signal back()

    ListView {
        id: list
        anchors.fill: parent
        anchors.margins: 12
        clip: true
        model: Library.tracks
        ScrollBar.vertical: ScrollBar {}

        header: ColumnLayout {
            width: list.width
            spacing: 6

            Button {
                text: qsTr("‹ Back")
                flat: true
                onClicked: root.back()
            }
            Cover {
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: Math.min(list.width, 300)
                Layout.preferredHeight: Layout.preferredWidth
                thumb: root.thumb
            }
            Label {
                Layout.fillWidth: true
                text: root.title
                color: "white"
                font.pixelSize: 20
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter
            }
            Label {
                Layout.fillWidth: true
                text: root.year > 0 ? root.artist + " · " + root.year : root.artist
                color: "#a0a0a0"
                horizontalAlignment: Text.AlignHCenter
            }
            Flow {
                Layout.fillWidth: true
                Layout.bottomMargin: 10
                spacing: 6
                Button { text: qsTr("Play"); onClicked: Library.playAlbum(false) }
                Button { text: qsTr("Shuffle"); onClicked: Library.playAlbum(true) }
                Button { text: qsTr("Play next"); onClicked: Library.queueAlbum(true) }
                Button { text: qsTr("Add to queue"); onClicked: Library.queueAlbum(false) }
            }
        }

        section.property: "disc"
        section.delegate: Label {
            required property string section
            visible: Library.discCount > 1
            height: visible ? implicitHeight : 0
            text: qsTr("Disc %1").arg(section)
            color: "#a0a0a0"
            topPadding: 10
            bottomPadding: 4
        }

        delegate: Item {
            id: row
            required property int index
            required property int number
            required property int trackId
            required property string title
            required property string duration
            width: list.width
            height: 36

            RowLayout {
                anchors.fill: parent
                spacing: 10
                Label {
                    Layout.preferredWidth: 22
                    text: row.number
                    color: "#808080"
                    horizontalAlignment: Text.AlignRight
                }
                Label {
                    Layout.fillWidth: true
                    text: row.title
                    color: row.trackId === Playback.trackId ? "#8ab4f8" : "white"
                    elide: Text.ElideRight
                }
                Label {
                    text: row.duration
                    color: "#808080"
                }
            }
            TapHandler { onTapped: Library.playTrack(row.index) }
            TapHandler {
                acceptedButtons: Qt.RightButton
                onTapped: trackMenu.popup()
            }
            Menu {
                id: trackMenu
                MenuItem { text: qsTr("Play next"); onTriggered: Library.queueTrack(row.index, true) }
                MenuItem { text: qsTr("Add to queue"); onTriggered: Library.queueTrack(row.index, false) }
            }
        }
    }
}
