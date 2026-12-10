import QtQuick
import QtQuick.Controls
import Simplex

// A heading in capitals over a thin rule, with an optional note on the right.
Item {
    id: root
    property string text
    property string note
    implicitHeight: 30

    Label {
        anchors { left: parent.left; bottom: rule.top; bottomMargin: 6 }
        text: root.text.toUpperCase()
        color: Theme.text
        font.pixelSize: 12 * Theme.fontScale
        font.weight: Font.Bold
        font.letterSpacing: 0.4
    }
    Label {
        anchors { right: parent.right; bottom: rule.top; bottomMargin: 6 }
        text: root.note
        color: Theme.subtext
        font.pixelSize: 12 * Theme.fontScale
    }
    Rectangle {
        id: rule
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 1
        color: Theme.text
        opacity: 0.15
    }
}
