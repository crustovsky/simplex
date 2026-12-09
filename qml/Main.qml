import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Simplex

ApplicationWindow {
    id: window
    width: 380
    height: 640
    minimumWidth: 320
    minimumHeight: 480
    visible: true
    title: "Simplex"
    color: "#141414"

    // Placeholder until the library views exist.
    ColumnLayout {
        anchors.centerIn: parent
        spacing: 12
        visible: Session.state === Session.Connected

        Label {
            Layout.alignment: Qt.AlignHCenter
            text: Session.serverName
            color: "white"
            font.pixelSize: 22
        }
        Label {
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("Connected. Library: %1").arg(Session.libraryTitle)
            color: "#a0a0a0"
        }
        Button {
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("Sign out")
            onClicked: Session.signOut()
        }
    }

    SignIn {
        anchors.fill: parent
        visible: Session.state !== Session.Connected
    }
}
