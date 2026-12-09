import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Simplex

ApplicationWindow {
    id: window
    width: 340
    height: 580
    // Compact: one fixed size, like a small player. A window that cannot be resized is
    // floated by tiling window managers. Otherwise it is an ordinary resizable window.
    minimumWidth: Theme.compact ? 340 : 320
    minimumHeight: Theme.compact ? 580 : 480
    maximumWidth: Theme.compact ? 340 : 16777215
    maximumHeight: Theme.compact ? 580 : 16777215
    // Leaving compact gives a roomier window at once. A tiling window manager decides
    // floating or tiled when a window opens, so there it tiles from the next start.
    Connections {
        target: Theme
        function onCompactChanged() {
            if (!Theme.compact)
                Qt.callLater(() => { window.width = 960; window.height = 720 })
        }
    }
    visible: true
    title: "Simplex"
    color: Theme.window

    // Every control of the Basic style takes its colours from here.
    palette {
        window: Theme.window
        windowText: Theme.text
        base: Theme.field
        text: Theme.text
        button: Theme.field
        buttonText: Theme.text
        brightText: Theme.subtext
        placeholderText: Theme.faint
        highlight: Theme.accent
        highlightedText: Theme.onAccent
        mid: Theme.pressed
        midlight: Theme.field
        dark: Theme.surface
        light: Theme.pressed // the highlighted row of a menu
    }

    Backdrop {
        anchors.fill: parent
    }

    // The library shows as soon as a server is remembered, also while still connecting.
    readonly property bool signedIn: Session.state === Session.Connected
                                     || (Session.state === Session.Connecting && Session.hasServer)

    StackView {
        id: stack
        objectName: "stack"
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: bar.top }
        visible: window.signedIn
        initialItem: LibraryView {
            objectName: "library"
            onAlbumPicked: (albumId, title, artist, year, thumb) => window.showAlbum(albumId, title, artist, year, thumb)
            onArtistPicked: (artistId, name) => {
                Library.openArtist(artistId)
                stack.push(artistView, {artistId: artistId, name: name})
            }
            onPlaylistPicked: (playlistId, title) => {
                Library.openPlaylist(playlistId)
                stack.push(playlistView, {playlistId: playlistId, title: title})
            }
        }
    }

    Component {
        id: playlistView
        PlaylistView {
            onBack: stack.pop()
        }
    }

    function showAlbum(albumId, title, artist, year, thumb) {
        Library.openAlbum(albumId)
        stack.push(albumView, {albumId: albumId, title: title, artist: artist, year: year, thumb: thumb})
    }

    Component {
        id: artistView
        ArtistView {
            onBack: stack.pop()
            onAlbumPicked: (albumId, title, artist, year, thumb) => window.showAlbum(albumId, title, artist, year, thumb)
        }
    }

    // Tapping the bar opens Now Playing over the library; tapping again closes it.
    property bool queueOpen: false
    NowPlayingView {
        anchors { left: parent.left; right: parent.right }
        height: window.height
        z: 2 // over the player bar too: this view has the controls itself
        y: window.queueOpen && Playback.active ? 0 : window.height
        visible: y < window.height
        Behavior on y { NumberAnimation { duration: 200; easing.type: Easing.OutCubic } }
        onCloseRequested: window.queueOpen = false
    }
    Shortcut {
        sequence: "Escape"
        enabled: window.queueOpen
        onActivated: window.queueOpen = false
    }

    PlayerBar {
        id: bar
        z: 1
        onExpandRequested: window.queueOpen = !window.queueOpen
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        visible: window.signedIn && Playback.active
        height: visible ? implicitHeight : 0
    }

    Component {
        id: albumView
        AlbumView {
            onBack: stack.pop()
        }
    }

    SignIn {
        anchors.fill: parent
        visible: !window.signedIn
    }
}
