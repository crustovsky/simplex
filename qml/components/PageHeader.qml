import QtQuick
import QtQuick.Controls
import Simplex

// The top of a page: its title in the middle, a way back on the left when there is one.
Item {
    id: root
    property string title
    property bool canGoBack: true
    signal back()
    implicitHeight: 44

    IconButton {
        anchors { left: parent.left; leftMargin: 4; verticalCenter: parent.verticalCenter }
        visible: root.canGoBack
        name: "back"
        onClicked: root.back()
    }
    Marquee {
        anchors { left: parent.left; right: parent.right; leftMargin: 48; rightMargin: 48; verticalCenter: parent.verticalCenter }
        centered: true
        text: root.title
        color: Theme.text
        font.pixelSize: 17 * Theme.fontScale
        font.weight: Font.DemiBold
    }
}
