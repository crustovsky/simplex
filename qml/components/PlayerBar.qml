import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Simplex

// What is playing, with the basic controls. The Now Playing view will grow out of this.
Rectangle {
    id: root
    implicitHeight: 76
    color: "#1e1e1e"
    signal expandRequested()

    Slider {
        id: seek
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 16
        from: 0
        to: Math.max(1, Playback.duration)
        // Follow playback, except while the user drags.
        value: pressed ? value : Playback.position
        onPressedChanged: if (!pressed) Playback.seek(value)
    }

    RowLayout {
        anchors { left: parent.left; right: parent.right; top: seek.bottom; bottom: parent.bottom; margins: 8 }
        spacing: 10

        Cover {
            Layout.preferredWidth: 44
            Layout.preferredHeight: 44
            thumb: Playback.thumb
            TapHandler { onTapped: root.expandRequested() }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            TapHandler { onTapped: root.expandRequested() }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            Label {
                Layout.fillWidth: true
                text: Playback.failed ? qsTr("Could not play. Press play to try again.")
                                     : Playback.buffering ? qsTr("Buffering…") : Playback.title
                color: "white"
                elide: Text.ElideRight
            }
            Label {
                Layout.fillWidth: true
                text: Playback.artist
                color: "#a0a0a0"
                elide: Text.ElideRight
                font.pixelSize: 11
            }
        }
        ToolButton { text: "⏮"; onClicked: Playback.previous() }
        ToolButton { text: Playback.paused ? "▶" : "⏸"; onClicked: Playback.toggle() }
        ToolButton { text: "⏭"; onClicked: Playback.next() }
    }
}
