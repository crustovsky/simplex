import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import Simplex

// The few settings there are.
Item {
    id: root
    signal headphonesRequested()

    PageHeader {
        id: header
        width: parent.width
        title: qsTr("Settings")
        canGoBack: false
    }
    Flickable {
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom }
        contentHeight: rows.height + 12
        clip: true
        ScrollBar.vertical: ScrollBar {}
        Column {
            id: rows
            width: parent.width

            ListRow {
                width: parent.width
                icon: "server"
                title: qsTr("Source")
                subtitle: Session.serverName ? Session.libraryTitle + " (" + Session.serverName + ")" : Session.libraryTitle
                // A server with several music libraries lets one be chosen.
                trailing: Session.libraries.length > 1 ? "forward" : ""
                onClicked: if (Session.libraries.length > 1) libraryMenu.popup()
                Menu {
                    id: libraryMenu
                    Repeater {
                        model: Session.libraries
                        MenuItem {
                            required property var modelData
                            text: modelData.title
                            checkable: true
                            checked: modelData.key === Session.libraryKey
                            onTriggered: Session.pickLibrary(modelData.key)
                        }
                    }
                }
            }
            // Only with a headless player named in the settings file (remoteHost).
            ListRow {
                width: parent.width
                visible: Playback.remoteHost.length > 0
                icon: "server"
                title: qsTr("Play on")
                subtitle: !Playback.remote ? qsTr("This device")
                        : Playback.remoteConnected ? Playback.remoteHost
                        : qsTr("%1 (not answering)").arg(Playback.remoteHost)
                onClicked: playOnMenu.popup()
                Menu {
                    id: playOnMenu
                    MenuItem {
                        text: qsTr("This device")
                        checkable: true
                        checked: !Playback.remote
                        onTriggered: Playback.remote = false
                    }
                    MenuItem {
                        text: Playback.remoteHost
                        checkable: true
                        checked: Playback.remote
                        onTriggered: Playback.remote = true
                    }
                }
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
                id: eqRow
                width: parent.width
                icon: "headphones"
                title: qsTr("Headphone correction")
                // For the output device above; each device keeps its own.
                subtitle: eqError.length > 0 ? eqError
                          : !Playback.hasEq ? qsTr("Off. Find your headphones")
                          : Playback.eqEnabled ? Playback.eqName : qsTr("Off (%1)").arg(Playback.eqName)
                property string eqError
                onClicked: eqMenu.popup()
                Menu {
                    id: eqMenu
                    // On, off and remove only show once there is a correction to act on.
                    MenuItem {
                        text: Playback.eqEnabled ? qsTr("Switch off") : qsTr("Switch on")
                        visible: Playback.hasEq
                        height: visible ? implicitHeight : 0
                        onTriggered: Playback.eqEnabled = !Playback.eqEnabled
                    }
                    MenuItem { text: qsTr("Find headphones…"); onTriggered: root.headphonesRequested() }
                    MenuItem { text: qsTr("Import a file…"); onTriggered: eqFile.open() }
                    MenuItem {
                        text: qsTr("Remove")
                        visible: Playback.hasEq
                        height: visible ? implicitHeight : 0
                        onTriggered: Playback.removeEq()
                    }
                }
                FileDialog {
                    id: eqFile
                    title: qsTr("AutoEq ParametricEQ.txt")
                    nameFilters: [qsTr("Text files (*.txt)"), qsTr("All files (*)")]
                    onAccepted: eqRow.eqError = Playback.importEq(selectedFile)
                }
                // Whatever went wrong last time is over once a correction is in place or gone.
                Connections {
                    target: Playback
                    function onEqChanged() { eqRow.eqError = "" }
                }
            }
            ListRow {
                width: parent.width
                icon: "level"
                title: qsTr("Loudness leveling")
                subtitle: Playback.leveling ? qsTr("On: albums play equally loud") : qsTr("Off")
                trailing: ""
                onClicked: Playback.leveling = !Playback.leveling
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

            Item { width: 1; height: 14 }
            SectionHeader {
                x: 12
                width: parent.width - 24
                text: qsTr("Keyboard")
            }
            Item { width: 1; height: 6 }
            // What Main.qml binds; keep the two in step.
            Repeater {
                model: [
                    ["Space", qsTr("Play or pause")],
                    ["Ctrl+→  Ctrl+←", qsTr("Next, previous")],
                    ["→  ←", qsTr("Forward, back 10 seconds")],
                    ["Ctrl+P", qsTr("Now Playing")],
                    ["Ctrl+L", qsTr("Love the track, or not")],
                    ["Ctrl+F  /", qsTr("Search")],
                    ["Ctrl+1 … 4", qsTr("Home, Library, Search, Settings")],
                    ["Esc", qsTr("Back")],
                    ["Ctrl+Q", qsTr("Quit")],
                ]
                Item {
                    id: key
                    required property var modelData
                    width: parent.width
                    height: 24
                    Label {
                        x: 16
                        anchors.verticalCenter: parent.verticalCenter
                        text: key.modelData[0]
                        color: Theme.text
                        font.pixelSize: 12 * Theme.fontScale
                    }
                    Label {
                        anchors { left: parent.left; leftMargin: 130; right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
                        text: key.modelData[1]
                        color: Theme.subtext
                        font.pixelSize: 12 * Theme.fontScale
                        elide: Text.ElideRight
                    }
                }
            }
        }
    }
}
