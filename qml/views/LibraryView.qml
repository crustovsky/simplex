import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Simplex

Item {
    id: root
    signal albumPicked(int albumId, string title, string artist, int year, string thumb)
    signal artistPicked(int artistId, string name)
    signal playlistPicked(int playlistId, string title)

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 10

        RowLayout {
            spacing: 6
            TabBar {
                id: tabs
                objectName: "tabs"
                Layout.fillWidth: true
                font.pixelSize: 13
                background: null
                TabButton { text: qsTr("Home") }
                TabButton { text: qsTr("Albums") }
                TabButton { text: qsTr("Artists") }
                TabButton { text: qsTr("Lists") }
                TabButton { text: qsTr("Search") }
            }
            ToolButton {
                text: "⋮"
                onClicked: {
                    deviceItems.model = Playback.devices() // as they are right now
                    appMenu.popup()
                }
                Menu {
                    id: appMenu
                    Menu {
                        title: qsTr("Output device")
                        Repeater {
                            id: deviceItems
                            MenuItem {
                                required property var modelData
                                text: modelData.description
                                checkable: true
                                checked: modelData.name === Playback.device
                                onTriggered: Playback.device = modelData.name
                            }
                        }
                    }
                    Menu {
                        title: qsTr("Theme")
                        Repeater {
                            model: [qsTr("Follow system"), qsTr("Dark"), qsTr("Light")]
                            MenuItem {
                                required property string modelData
                                required property int index
                                text: modelData
                                checkable: true
                                checked: Theme.mode === index
                                onTriggered: Theme.mode = index
                            }
                        }
                    }
                    MenuItem {
                        text: qsTr("Compact window")
                        checkable: true
                        checked: Theme.compact
                        onTriggered: Theme.compact = checked
                    }
                    MenuSeparator {}
                    MenuItem { text: qsTr("Sign out"); onTriggered: Session.signOut() }
                }
            }
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: tabs.currentIndex

            // Home: what was played and added last.
            Flickable {
                clip: true
                contentHeight: home.height
                Column {
                    id: home
                    width: parent.width
                    spacing: 16
                    AlbumRow {
                        width: parent.width
                        heading: qsTr("Recently played")
                        model: Library.recentlyPlayed
                        onAlbumPicked: (albumId, title, artist, year, thumb) => root.albumPicked(albumId, title, artist, year, thumb)
                    }
                    AlbumRow {
                        width: parent.width
                        heading: qsTr("Recently added")
                        model: Library.recentlyAdded
                        onAlbumPicked: (albumId, title, artist, year, thumb) => root.albumPicked(albumId, title, artist, year, thumb)
                    }
                }
            }

            // Albums: everything, sorted and filtered locally.
            ColumnLayout {
                spacing: 10
                RowLayout {
                    spacing: 8
                    TextField {
                        Layout.fillWidth: true
                        placeholderText: qsTr("Filter albums")
                        text: Library.filter
                        onTextEdited: Library.filter = text
                    }
                    ComboBox {
                        model: [qsTr("Date added"), qsTr("Year"), qsTr("Artist"), qsTr("Title")]
                        currentIndex: Library.sort
                        onActivated: index => Library.sort = index
                    }
                }
                AlbumGrid {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    model: Library.albums
                    onAlbumPicked: (albumId, title, artist, year, thumb) => root.albumPicked(albumId, title, artist, year, thumb)
                }
            }

            // Artists.
            ColumnLayout {
                spacing: 10
                TextField {
                    Layout.fillWidth: true
                    placeholderText: qsTr("Filter artists")
                    text: Library.filter
                    onTextEdited: Library.filter = text
                }
                ListView {
                    id: artistList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: Library.artists
                    ScrollBar.vertical: ScrollBar {}
                    delegate: Item {
                        id: artistRow
                        required property int artistId
                        required property string title
                        required property string thumb
                        width: artistList.width
                        height: 52
                        Cover {
                            id: artistCover
                            y: 4
                            width: 44
                            height: 44
                            radius: 22
                            thumb: artistRow.thumb
                        }
                        Label {
                            anchors { left: artistCover.right; leftMargin: 12; right: parent.right; verticalCenter: parent.verticalCenter }
                            text: artistRow.title
                            color: Theme.text
                            elide: Text.ElideRight
                        }
                        TapHandler { onTapped: root.artistPicked(artistRow.artistId, artistRow.title) }
                    }
                }
            }

            // Playlists: make one, or open one.
            ColumnLayout {
                spacing: 10
                RowLayout {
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
                    id: playlistList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: Library.playlists
                    ScrollBar.vertical: ScrollBar {}
                    delegate: Item {
                        id: playlistRow
                        required property int playlistId
                        required property string title
                        required property int count
                        required property string thumb
                        width: playlistList.width
                        height: 52
                        Cover {
                            id: playlistCover
                            y: 4
                            width: 44
                            height: 44
                            thumb: playlistRow.thumb
                        }
                        Column {
                            anchors { left: playlistCover.right; leftMargin: 12; right: parent.right; verticalCenter: parent.verticalCenter }
                            Label {
                                width: parent.width
                                text: playlistRow.title
                                color: Theme.text
                                elide: Text.ElideRight
                            }
                            Label {
                                // Smart playlists come without a count.
                                visible: playlistRow.count > 0
                                text: playlistRow.count === 1 ? qsTr("1 track") : qsTr("%1 tracks").arg(playlistRow.count)
                                color: Theme.faint
                                font.pixelSize: 11
                            }
                        }
                        TapHandler { onTapped: root.playlistPicked(playlistRow.playlistId, playlistRow.title) }
                    }
                }
            }

            // Search across artists, albums and tracks, on the server.
            ColumnLayout {
                spacing: 10
                TextField {
                    Layout.fillWidth: true
                    placeholderText: qsTr("Search")
                    text: Library.query
                    onTextEdited: Library.query = text
                }
                ListView {
                    id: results
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: Library.results
                    ScrollBar.vertical: ScrollBar {}
                    section.property: "section"
                    section.delegate: Label {
                        required property string section
                        text: section
                        color: Theme.subtext
                        topPadding: 10
                        bottomPadding: 4
                    }
                    delegate: Item {
                        id: hit
                        required property int index
                        required property int kind
                        required property int itemId
                        required property string title
                        required property string subtitle
                        required property string thumb
                        required property int year
                        width: results.width
                        height: 52
                        Cover {
                            id: hitCover
                            y: 4
                            width: 44
                            height: 44
                            radius: hit.kind === 0 ? 22 : 4
                            thumb: hit.thumb
                        }
                        Column {
                            anchors { left: hitCover.right; leftMargin: 12; right: parent.right; verticalCenter: parent.verticalCenter }
                            Label {
                                width: parent.width
                                text: hit.title
                                color: Theme.text
                                elide: Text.ElideRight
                            }
                            Label {
                                width: parent.width
                                visible: text.length > 0
                                text: hit.subtitle
                                color: Theme.faint
                                font.pixelSize: 11
                                elide: Text.ElideRight
                            }
                        }
                        TapHandler {
                            onTapped: {
                                if (hit.kind === 0)
                                    root.artistPicked(hit.itemId, hit.title)
                                else if (hit.kind === 1)
                                    root.albumPicked(hit.itemId, hit.title, hit.subtitle, hit.year, hit.thumb)
                                else
                                    Library.playResult(hit.index)
                            }
                        }
                    }
                }
            }
        }
    }
}
