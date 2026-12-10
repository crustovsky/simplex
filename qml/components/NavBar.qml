import QtQuick
import Simplex

// The four places of the app, along the bottom.
Rectangle {
    id: root
    property int current: 0
    signal picked(int index)
    implicitHeight: 46
    color: Theme.navigation

    Row {
        anchors.fill: parent
        Repeater {
            model: ["home", "library", "search", "settings"]
            Item {
                id: place
                required property string modelData
                required property int index
                width: root.width / 4
                height: root.height
                IconButton {
                    anchors.centerIn: parent
                    name: place.modelData
                    size: 24
                    dim: root.current !== place.index
                    onClicked: root.picked(place.index)
                }
            }
        }
    }
}
