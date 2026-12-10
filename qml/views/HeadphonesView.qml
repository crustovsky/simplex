import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Simplex

// Find a headphone model in AutoEq's results and use its correction.
Item {
    id: root
    signal back()

    Component.onCompleted: {
        Headphones.query = ""
        Headphones.load()
    }
    Connections {
        target: Headphones
        function onPicked() { root.back() } // it is applied; Settings shows which
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        PageHeader {
            Layout.fillWidth: true
            title: qsTr("Headphones")
            onBack: root.back()
        }
        TextField {
            id: field
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 12
            Layout.bottomMargin: 4
            leftPadding: 38
            placeholderText: qsTr("Model, for example HD 600")
            onTextEdited: Headphones.query = text
            Icon {
                x: 12
                anchors.verticalCenter: parent.verticalCenter
                name: "search"
                size: 18
                color: Theme.subtext
            }
            Component.onCompleted: forceActiveFocus()
        }
        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: Headphones
            ScrollBar.vertical: ScrollBar {}
            delegate: ListRow {
                required property int index
                required property string name
                required property string source
                width: list.width
                icon: "headphones"
                title: name
                subtitle: source
                trailing: ""
                onClicked: Headphones.pick(index)
            }

            // What is going on, in place of an empty list.
            Label {
                parent: list
                anchors.centerIn: parent
                width: parent.width - 48
                visible: list.count === 0 || Headphones.loading
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                color: Theme.subtext
                font.pixelSize: 13
                text: Headphones.error.length > 0 ? Headphones.error
                      : Headphones.loading ? qsTr("Fetching…")
                      : field.text.trim().length === 0 ? qsTr("%1 measured models from AutoEq. Type to search.").arg(Headphones.total)
                      : qsTr("Nothing matches “%1”").arg(field.text.trim())
            }
        }
    }
}
