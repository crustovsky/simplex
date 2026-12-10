import QtQuick
import QtQuick.Controls
import Simplex

// A row of a list: a picture or an icon, a title, a smaller line under it, and
// something on the right (a chevron by default).
Item {
    id: root
    property string title
    property string subtitle
    property string thumb       // cover art; leave empty for none
    property bool round: false  // artists are round
    property string icon        // an icon in place of the picture
    property string trailing: "forward"
    property bool highlighted: false
    signal clicked()
    signal trailingClicked()
    implicitHeight: 56

    Rectangle {
        anchors.fill: parent
        color: Theme.text
        opacity: hover.hovered ? 0.05 : 0
    }
    Cover {
        id: picture
        anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter }
        visible: root.thumb.length > 0 || (!root.icon && root.round)
        width: 48
        height: 48
        radius: root.round ? 24 : 4
        thumb: root.thumb
    }
    Icon {
        id: glyph
        anchors { left: parent.left; leftMargin: 16; verticalCenter: parent.verticalCenter }
        visible: root.icon.length > 0
        name: root.icon
        size: 24
        color: Theme.subtext
    }
    Column {
        anchors {
            left: picture.visible ? picture.right : glyph.visible ? glyph.right : parent.left
            leftMargin: picture.visible ? 12 : glyph.visible ? 16 : 12
            right: tail.left
            rightMargin: 4
            verticalCenter: parent.verticalCenter
        }
        spacing: 1
        // Lines that do not fit scroll while the pointer is on the row.
        Marquee {
            width: parent.width
            active: hover.hovered
            pause: 600
            text: root.title
            color: root.highlighted ? Theme.accent : Theme.text
            font.pixelSize: 14
        }
        Marquee {
            width: parent.width
            visible: text.length > 0
            active: hover.hovered
            pause: 600
            text: root.subtitle
            color: Theme.subtext
            font.pixelSize: 12
        }
    }
    HoverHandler { id: hover }
    TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: root.clicked() }
    IconButton {
        id: tail
        anchors { right: parent.right; rightMargin: 4; verticalCenter: parent.verticalCenter }
        visible: root.trailing.length > 0
        width: visible ? implicitWidth : 8
        name: root.trailing
        size: 18
        color: Theme.subtext
        onClicked: root.trailing === "forward" ? root.clicked() : root.trailingClicked()
    }
}
