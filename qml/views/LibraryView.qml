import QtQuick
import Simplex

// The library's parts, each opening its own page.
Item {
    id: root
    signal sectionPicked(string name)

    PageHeader {
        id: header
        width: parent.width
        title: qsTr("Library")
        canGoBack: false
    }
    Column {
        anchors { left: parent.left; right: parent.right; top: header.bottom }
        ListRow { width: parent.width; icon: "artist"; title: qsTr("Artists"); onClicked: root.sectionPicked("artists") }
        ListRow { width: parent.width; icon: "album"; title: qsTr("Albums"); onClicked: root.sectionPicked("albums") }
        ListRow { width: parent.width; icon: "playlist"; title: qsTr("Playlists"); onClicked: root.sectionPicked("playlists") }
    }
}
