import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Simplex

// What is playing, in a strip tinted by its cover. Tapping it opens Now Playing.
Rectangle {
    id: root
    implicitHeight: 58
    color: Theme.bar
    signal expandRequested()

    // How far the track is, as a line along the top edge.
    Rectangle {
        z: 1
        width: parent.width
        height: 2
        color: Theme.text
        opacity: 0.12
    }
    Rectangle {
        z: 1
        width: Playback.duration > 0 ? parent.width * Math.min(1, Playback.position / Playback.duration) : 0
        height: 2
        color: Theme.accent
    }

    RowLayout {
        anchors.fill: parent
        spacing: 12

        Cover {
            Layout.preferredWidth: root.height
            Layout.preferredHeight: root.height
            radius: 0
            thumb: Playback.thumb
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 1
            Marquee {
                Layout.fillWidth: true
                text: Playback.artist
                color: Theme.text
                opacity: 0.8
                font.pixelSize: 12 * Theme.fontScale
            }
            Marquee {
                Layout.fillWidth: true
                text: Playback.failed ? qsTr("Could not play. Press play to try again.")
                                     : Playback.buffering ? qsTr("Buffering…") : Playback.title
                color: Theme.text
                font.pixelSize: 13 * Theme.fontScale
                font.weight: Font.DemiBold
            }
        }
        IconButton { name: Playback.paused ? "play" : "pause"; onClicked: Playback.toggle() }
        IconButton { Layout.rightMargin: 6; name: "next"; onClicked: Playback.next() }
    }
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: root.expandRequested() }
}
