import QtQuick
import QtQuick.Templates as T

// A symbol on its own; a round patch shows under the pointer.
T.ToolButton {
    id: control
    implicitWidth: Math.max(implicitBackgroundWidth, implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight, implicitContentHeight + topPadding + bottomPadding)
    padding: 6

    contentItem: Text {
        text: control.text
        font: control.font
        color: control.palette.buttonText
        opacity: control.enabled ? 1 : 0.4
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
    background: Rectangle {
        implicitWidth: 40
        implicitHeight: 40
        radius: Math.min(width, height) / 2
        color: control.down ? control.palette.mid : control.palette.button
        opacity: control.down || control.hovered ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 100 } }
    }
}
