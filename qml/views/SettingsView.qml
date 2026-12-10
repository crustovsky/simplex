import QtQuick
import QtQuick.Controls
import Simplex

// The few settings there are.
Item {
    id: root

    PageHeader {
        id: header
        width: parent.width
        title: qsTr("Settings")
        canGoBack: false
    }
    Column {
        anchors { left: parent.left; right: parent.right; top: header.bottom }

        ListRow {
            width: parent.width
            icon: "server"
            title: qsTr("Source")
            subtitle: Session.serverName ? Session.libraryTitle + " (" + Session.serverName + ")" : Session.libraryTitle
            trailing: ""
        }
        ListRow {
            width: parent.width
            icon: "speaker"
            title: qsTr("Output device")
            subtitle: deviceMenu.currentName
            onClicked: {
                deviceItems.model = Playback.devices() // as they are right now
                deviceMenu.popup()
            }
            Menu {
                id: deviceMenu
                property string currentName: {
                    for (const d of Playback.devices())
                        if (d.name === Playback.device)
                            return d.description
                    return qsTr("System default")
                }
                Repeater {
                    id: deviceItems
                    MenuItem {
                        required property var modelData
                        text: modelData.description
                        checkable: true
                        checked: modelData.name === Playback.device
                        onTriggered: Playback.device = modelData.name
                    }
                }
            }
        }
        ListRow {
            id: themeRow
            readonly property var names: [qsTr("Follow system"), qsTr("Dark"), qsTr("Light")]
            width: parent.width
            icon: "theme"
            title: qsTr("Theme")
            subtitle: names[Theme.mode]
            onClicked: themeMenu.popup()
            Menu {
                id: themeMenu
                Repeater {
                    model: themeRow.names
                    MenuItem {
                        required property string modelData
                        required property int index
                        text: modelData
                        checkable: true
                        checked: Theme.mode === index
                        onTriggered: {
                            Theme.mode = index
                            checked = Qt.binding(() => Theme.mode === index)
                        }
                    }
                }
            }
        }
        ListRow {
            width: parent.width
            icon: "signout"
            title: qsTr("Sign out")
            trailing: ""
            onClicked: Session.signOut()
        }
    }
}
