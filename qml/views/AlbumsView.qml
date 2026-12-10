import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Simplex

// All albums, sorted and filtered locally. A part of the Library page.
Item {
    id: root
    signal albumPicked(int albumId, string title, string artist, int year, string thumb)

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
                placeholderText: qsTr("Filter albums")
                text: Library.filter
                onTextEdited: Library.filter = text
                // Albums and artists share the filter; each page starts without the other's.
                Component.onCompleted: Library.filter = ""
            }
            IconButton {
                name: "settings"
                size: 20
                color: Library.source !== 0 ? Theme.accent : Theme.text // lit while only one source shows
                onClicked: sortMenu.popup()
                Menu {
                    id: sortMenu
                    Repeater {
                        model: [qsTr("Date added"), qsTr("Year"), qsTr("Artist"), qsTr("Title")]
                        MenuItem {
                            required property string modelData
                            required property int index
                            text: modelData
                            checkable: true
                            checked: Library.sort === index
                            onTriggered: {
                                Library.sort = index
                                // Picking the current one again must not untick it.
                                checked = Qt.binding(() => Library.sort === index)
                            }
                        }
                    }
                    MenuSeparator {}
                    Repeater {
                        model: [qsTr("Ascending"), qsTr("Descending")]
                        MenuItem {
                            required property string modelData
                            required property int index
                            text: modelData
                            checkable: true
                            checked: Library.descending === (index === 1)
                            onTriggered: {
                                Library.descending = index === 1
                                checked = Qt.binding(() => Library.descending === (index === 1))
                            }
                        }
                    }
                    MenuSeparator {}
                    Repeater {
                        model: [qsTr("All sources"), qsTr("Local only"), qsTr("Tidal only")]
                        MenuItem {
                            required property string modelData
                            required property int index
                            text: modelData
                            checkable: true
                            checked: Library.source === index
                            onTriggered: {
                                Library.source = index
                                checked = Qt.binding(() => Library.source === index)
                            }
                        }
                    }
                }
            }
        }
        AlbumGrid {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 5
            Layout.rightMargin: 5
            model: Library.albums
            onAlbumPicked: (albumId, title, artist, year, thumb) => root.albumPicked(albumId, title, artist, year, thumb)
        }
    }
}
