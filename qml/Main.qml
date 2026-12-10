import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Simplex

ApplicationWindow {
    id: window
    // Small by default, like a mini player, and resizable. The starting size is
    // windowWidth and windowHeight in settings.json. A tiling window manager needs a
    // rule of its own to float it (window class "simplex").
    width: Theme.windowWidth
    height: Theme.windowHeight
    minimumWidth: 300
    minimumHeight: 460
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

    // One stack of pages. The navigation bar swaps the page at its bottom; albums,
    // artists and playlists are pushed on top of it.
    StackView {
        id: stack
        objectName: "stack"
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: bar.top }
        visible: window.signedIn
        initialItem: homeView
    }
    function go(place) {
        nav.current = place
        stack.replace(null, [homeView, libraryView, searchView, settingsView][place], StackView.Immediate)
    }
    // The part of the library last looked at; the Library page opens on it.
    property string librarySection: "albums"
    function openSection(name) {
        librarySection = name
    }
    function showAlbum(albumId, title, artist, year, thumb) {
        Library.openAlbum(albumId)
        stack.push(albumView, {albumId: albumId, title: title, artist: artist, year: year, thumb: thumb})
    }
    function showArtist(artistId, name, thumb) {
        Library.openArtist(artistId)
        stack.push(artistView, {artistId: artistId, name: name, thumb: thumb})
    }
    Connections {
        target: Library
        // From an album to its artist: back to the artist's page if the album was opened
        // from there, a new page otherwise.
        function onArtistRequested(artistId, name, thumb) {
            const top = stack.currentItem, under = stack.depth > 1 ? stack.get(stack.depth - 2) : null
            const fromNowPlaying = window.queueOpen
            window.queueOpen = false // asked from Now Playing: the page is underneath it
            if (top && top.artistId === artistId)
                return
            if (!fromNowPlaying && under && under.artistId === artistId)
                stack.pop()
            else
                window.showArtist(artistId, name, thumb)
        }
    }
    function showHeadphones() {
        stack.push(headphonesView)
    }
    function showPlaylist(playlistId, title) {
        Library.openPlaylist(playlistId)
        stack.push(playlistView, {playlistId: playlistId, title: title})
    }

    Component {
        id: homeView
        HomeView { onAlbumPicked: (albumId, title, artist, year, thumb) => window.showAlbum(albumId, title, artist, year, thumb) }
    }
    Component {
        id: libraryView
        LibraryView {
            section: window.librarySection
            onSectionPicked: name => window.openSection(name)
            onAlbumPicked: (albumId, title, artist, year, thumb) => window.showAlbum(albumId, title, artist, year, thumb)
            onArtistPicked: (artistId, name, thumb) => window.showArtist(artistId, name, thumb)
            onPlaylistPicked: (playlistId, title) => window.showPlaylist(playlistId, title)
        }
    }
    Component {
        id: searchView
        SearchView {
            onAlbumPicked: (albumId, title, artist, year, thumb) => window.showAlbum(albumId, title, artist, year, thumb)
            onArtistPicked: (artistId, name, thumb) => window.showArtist(artistId, name, thumb)
        }
    }
    Component {
        id: settingsView
        SettingsView { onHeadphonesRequested: window.showHeadphones() }
    }
    Component {
        id: headphonesView
        HeadphonesView { onBack: stack.pop() }
    }
    Component {
        id: albumView
        AlbumView { onBack: stack.pop() }
    }
    Component {
        id: artistView
        ArtistView {
            onBack: stack.pop()
            onAlbumPicked: (albumId, title, artist, year, thumb) => window.showAlbum(albumId, title, artist, year, thumb)
        }
    }
    Component {
        id: playlistView
        PlaylistView { onBack: stack.pop() }
    }

    // Tapping the player strip opens Now Playing over everything.
    property bool queueOpen: false
    NowPlayingView {
        anchors { left: parent.left; right: parent.right }
        height: window.height
        z: 2
        // How far it is open, 0 to 1. Animating this and not y keeps a resize of the
        // window from sliding the closed sheet into view.
        property real shown: window.queueOpen && Playback.active ? 1 : 0
        Behavior on shown { NumberAnimation { duration: 200; easing.type: Easing.OutCubic } }
        y: (1 - shown) * window.height
        visible: shown > 0
        onCloseRequested: window.queueOpen = false
    }
    Connections {
        target: Playback
        // When the queue ends the sheet goes; it must not come back by itself with the next album.
        function onTrackChanged() {
            if (!Playback.active)
                window.queueOpen = false
        }
    }
    Shortcut {
        sequence: "Escape"
        onActivated: window.queueOpen ? window.queueOpen = false : stack.depth > 1 ? stack.pop() : undefined
    }
    // The keyboard. Keys that type (space, arrows) go to a text field first when one
    // has the focus. The list on the Settings page says the same; keep them in step.
    Shortcut { sequence: "Space"; enabled: window.signedIn; onActivated: Playback.toggle() }
    Shortcut { sequence: "Ctrl+Right"; enabled: window.signedIn; onActivated: Playback.next() }
    Shortcut { sequence: "Ctrl+Left"; enabled: window.signedIn; onActivated: Playback.previous() }
    Shortcut { sequence: "Right"; enabled: window.signedIn; onActivated: Playback.seek(Playback.position + 10) }
    Shortcut { sequence: "Left"; enabled: window.signedIn; onActivated: Playback.seek(Playback.position - 10) }
    Shortcut { sequences: ["Ctrl+F", "/"]; enabled: window.signedIn; onActivated: { window.queueOpen = false; window.go(2) } }
    Shortcut { sequence: "Ctrl+1"; enabled: window.signedIn; onActivated: { window.queueOpen = false; window.go(0) } }
    Shortcut { sequence: "Ctrl+2"; enabled: window.signedIn; onActivated: { window.queueOpen = false; window.go(1) } }
    Shortcut { sequence: "Ctrl+3"; enabled: window.signedIn; onActivated: { window.queueOpen = false; window.go(2) } }
    Shortcut { sequence: "Ctrl+4"; enabled: window.signedIn; onActivated: { window.queueOpen = false; window.go(3) } }
    Shortcut { sequence: "Ctrl+P"; enabled: window.signedIn && Playback.active; onActivated: window.queueOpen = !window.queueOpen }
    Shortcut { sequence: "Ctrl+L"; enabled: window.signedIn && Playback.active; onActivated: Playback.loved = !Playback.loved }
    Shortcut { sequence: "Ctrl+Q"; onActivated: Qt.quit() }

    PlayerBar {
        id: bar
        z: 1
        onExpandRequested: window.queueOpen = true
        anchors { left: parent.left; right: parent.right; bottom: nav.top }
        visible: window.signedIn && Playback.active
        height: visible ? implicitHeight : 0
    }
    NavBar {
        id: nav
        z: 1
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        visible: window.signedIn
        height: visible ? implicitHeight : 0
        onPicked: index => window.go(index)
    }

    SignIn {
        anchors.fill: parent
        visible: !window.signedIn
    }
}
