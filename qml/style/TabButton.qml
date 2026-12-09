import QtQuick
import QtQuick.Templates as T

// A word; the chosen one is bright and underlined in the accent colour.
T.TabButton {
    id: control
    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    implicitHeight: 36
    horizontalPadding: 7
    // As wide as its word. The bar would otherwise give every tab the same width, and
    // cut the longer words short in a narrow window.
    width: implicitWidth

    contentItem: Text {
        text: control.text
        font: control.font
        color: control.checked ? control.palette.buttonText : control.palette.placeholderText
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        Behavior on color { ColorAnimation { duration: 150 } }
    }
    background: Item {
        Rectangle {
            anchors { bottom: parent.bottom; horizontalCenter: parent.horizontalCenter }
            width: control.checked ? Math.min(parent.width, 24) : 0
            height: 2
            radius: 1
            color: control.palette.highlight
            Behavior on width { NumberAnimation { duration: 150 } }
        }
    }
}
