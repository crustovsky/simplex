import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Simplex

Item {
    id: root
    property bool manual: false

    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(parent.width - 48, 320)
        spacing: 14

        Image {
            Layout.alignment: Qt.AlignHCenter
            source: "qrc:/simplex.svg"
            sourceSize: Qt.size(72, 72)
        }
        Label {
            Layout.alignment: Qt.AlignHCenter
            Layout.bottomMargin: 10
            text: "Simplex"
            color: Theme.text
            font.pixelSize: 28 * Theme.fontScale
        }

        // Signed out: one button, one fallback.
        Button {
            Layout.fillWidth: true
            visible: Session.state === Session.SignedOut && !root.manual
            highlighted: true
            text: qsTr("Sign in with Plex")
            onClicked: Session.signIn()
        }
        Label {
            Layout.alignment: Qt.AlignHCenter
            visible: Session.state === Session.SignedOut
            text: root.manual ? qsTr("Back to sign-in") : qsTr("Enter server address and token")
            color: Theme.accent
            font.underline: true
            TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: root.manual = !root.manual }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
        }
        TextField {
            id: address
            Layout.fillWidth: true
            visible: Session.state === Session.SignedOut && root.manual
            placeholderText: "https://….plex.direct:32500"
            inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase
        }
        TextField {
            id: token
            Layout.fillWidth: true
            visible: address.visible
            placeholderText: qsTr("Plex token")
            echoMode: TextInput.Password
            onAccepted: connectButton.clicked()
        }
        Button {
            id: connectButton
            Layout.fillWidth: true
            visible: address.visible
            highlighted: true
            text: qsTr("Connect")
            onClicked: Session.connectManually(address.text, token.text)
        }

        // Waiting for the browser.
        Label {
            Layout.fillWidth: true
            visible: Session.state === Session.WaitingForSignIn
            text: qsTr("Finish signing in in your browser. If it did not open, use this link:")
            color: Theme.subtext
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
        }
        TextEdit {
            Layout.fillWidth: true
            visible: Session.state === Session.WaitingForSignIn
            text: Session.authUrl
            color: Theme.accent
            readOnly: true
            selectByMouse: true
            wrapMode: TextEdit.WrapAnywhere
            font.pixelSize: 11 * Theme.fontScale
        }

        // Discovering and probing.
        BusyIndicator {
            Layout.alignment: Qt.AlignHCenter
            visible: Session.state === Session.Connecting || Session.state === Session.WaitingForSignIn
            running: visible
        }
        Label {
            Layout.alignment: Qt.AlignHCenter
            visible: Session.state === Session.Connecting
            text: qsTr("Connecting…")
            color: Theme.subtext
        }

        // Several servers on the account.
        Label {
            Layout.alignment: Qt.AlignHCenter
            visible: Session.state === Session.ChoosingServer
            text: qsTr("Choose a server")
            color: Theme.subtext
        }
        Repeater {
            model: Session.state === Session.ChoosingServer ? Session.serverNames : []
            Button {
                required property string modelData
                required property int index
                Layout.fillWidth: true
                text: modelData
                onClicked: Session.pickServer(index)
            }
        }

        Label {
            Layout.fillWidth: true
            visible: text.length > 0
            text: Session.error
            color: Theme.danger
            wrapMode: Text.WrapAnywhere
            horizontalAlignment: Text.AlignHCenter
        }

        Button {
            Layout.fillWidth: true
            visible: Session.state === Session.Unreachable
            text: qsTr("Try again")
            onClicked: Session.retry()
        }
        Button {
            Layout.fillWidth: true
            visible: Session.state === Session.WaitingForSignIn || Session.state === Session.Connecting
            text: qsTr("Cancel")
            onClicked: Session.cancel()
        }
        Button {
            Layout.fillWidth: true
            visible: Session.state === Session.Unreachable || Session.state === Session.ChoosingServer
            text: qsTr("Sign out")
            onClicked: Session.signOut()
        }
    }
}
