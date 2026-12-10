import QtQuick
import QtQuick.Controls
import Simplex

// The top of a page: its title in the middle, a way back on the left when there is one.
Item {
    id: root
    property string title
    property bool canGoBack: true
    signal back()
    implicitHeight: 48

    IconButton {
        anchors { left: parent.left; leftMargin: 4; verticalCenter: parent.verticalCenter }
        visible: root.canGoBack
        name: "back"
        onClicked: root.back()
    }
    Label {
        anchors { left: parent.left; right: parent.right; leftMargin: 48; rightMargin: 48; verticalCenter: parent.verticalCenter }
        text: root.title
        color: Theme.text
        font.pixelSize: 17
        font.weight: Font.DemiBold
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideRight
    }
}
