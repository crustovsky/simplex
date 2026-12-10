import QtQuick
import Simplex

// An icon to press. A round patch shows under the pointer.
Item {
    id: root
    property alias name: icon.name
    property alias size: icon.size
    property alias color: icon.color
    property bool dim: false // an option that is switched off
    signal clicked()
    implicitWidth: icon.size + 16
    implicitHeight: icon.size + 16

    Rectangle {
        anchors.fill: parent
        radius: Math.min(width, height) / 2
        color: Theme.text
        opacity: tap.pressed ? 0.16 : hover.hovered ? 0.08 : 0
        Behavior on opacity { NumberAnimation { duration: 100 } }
    }
    Icon {
        id: icon
        anchors.centerIn: parent
        opacity: !root.enabled ? 0.3 : root.dim ? 0.4 : 1
    }
    HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
    TapHandler { id: tap; gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: root.clicked() }
}
