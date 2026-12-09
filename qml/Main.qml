import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Simplex

ApplicationWindow {
    id: window
    width: 380
    height: 640
    minimumWidth: 320
    minimumHeight: 480
    visible: true
    title: "Simplex"
    color: "#141414"

    // The library shows as soon as a server is remembered, also while still connecting.
    readonly property bool signedIn: Session.state === Session.Connected
                                     || (Session.state === Session.Connecting && Session.hasServer)

    StackView {
        id: stack
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: bar.top }
        visible: window.signedIn
        initialItem: LibraryView {
            onAlbumPicked: (albumId, title, artist, year, thumb) => {
                Library.openAlbum(albumId)
                stack.push(albumView, {albumId: albumId, title: title, artist: artist, year: year, thumb: thumb})
            }
        }
    }

    PlayerBar {
        id: bar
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
