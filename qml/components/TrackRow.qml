import QtQuick
import QtQuick.Layouts
import Simplex

// A track in a list that can be reordered: a grip to drag it by, its cover, the title
// over the artist and length, and a cross to take it out. Used by the queue and by
// playlists; what a tap, a move and the cross do is up to them.
Item {
    id: row
    required property int index
    required property string title
    required property string artist
    required property string duration
    required property string thumb
    property bool highlighted: false
    property bool removable: true
    signal played()
    signal removed()
    signal movedOnto(int from) // the row dragged from that place is now over this one
    signal dropped()           // the drag ended
    width: ListView.view.width
    height: 46
    HoverHandler { id: rowHover }

    // The row lifts out of the list while it is dragged by its grip.
    Rectangle {
        id: content
        width: row.width
        height: row.height
        radius: 4
        color: grip.pressed ? Theme.pressed : "transparent"
        Drag.active: grip.pressed
        Drag.source: row
        Drag.hotSpot.y: height / 2
        states: State {
            when: grip.pressed
            ParentChange { target: content; parent: row.ListView.view }
        }

        RowLayout {
            anchors.fill: parent
            spacing: 6
            Item {
                Layout.preferredWidth: 26
                Layout.fillHeight: true
                Icon { anchors.centerIn: parent; name: "grip"; size: 16; color: Theme.faint }
                MouseArea {
                    id: grip
                    anchors.fill: parent
                    cursorShape: Qt.SizeVerCursor
                    drag.target: content
                    drag.axis: Drag.YAxis
                    onReleased: row.dropped()
                    onCanceled: row.dropped()
                }
            }
            Cover {
                Layout.preferredWidth: 38
                Layout.preferredHeight: 38
                radius: 3
                thumb: row.thumb
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1
                Marquee {
                    Layout.fillWidth: true
                    active: rowHover.hovered
                    pause: 600
                    text: row.title
                    color: row.highlighted ? Theme.accent : Theme.text
                    font.pixelSize: 14 * Theme.fontScale
                }
                Marquee {
                    Layout.fillWidth: true
                    active: rowHover.hovered
                    pause: 600
                    text: row.artist + " · " + row.duration
                    color: Theme.subtext
                    font.pixelSize: 12 * Theme.fontScale
                }
                TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: row.played() }
            }
            IconButton {
                name: "close"
                size: 16
                color: Theme.subtext
                visible: row.removable
                onClicked: row.removed()
            }
        }
    }

    DropArea {
        anchors.fill: parent
        onEntered: drag => {
            if (drag.source !== row)
                row.movedOnto(drag.source.index)
        }
    }
}
