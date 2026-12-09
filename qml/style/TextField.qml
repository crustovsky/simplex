import QtQuick
import QtQuick.Templates as T

T.TextField {
    id: control
    implicitWidth: 160
    implicitHeight: Math.max(36, contentHeight + topPadding + bottomPadding)
    leftPadding: 14
    rightPadding: 14
    verticalAlignment: TextInput.AlignVCenter
    color: control.palette.text
    selectionColor: control.palette.highlight
    selectedTextColor: control.palette.highlightedText
    placeholderTextColor: control.palette.placeholderText

    Text {
        x: control.leftPadding
        width: control.width - control.leftPadding - control.rightPadding
        height: control.height
        text: control.placeholderText
        font: control.font
        color: control.placeholderTextColor
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        visible: !control.length && !control.preeditText
    }
    background: Rectangle {
        radius: 10
        color: control.palette.base
        border.width: control.activeFocus ? 1 : 0
        border.color: control.palette.highlight
    }
}
