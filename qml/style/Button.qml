import QtQuick
import QtQuick.Templates as T

// A pill. "highlighted" marks the main action of a screen and takes the accent colour.
T.Button {
    id: control
    implicitWidth: Math.max(implicitBackgroundWidth, implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight, implicitContentHeight + topPadding + bottomPadding)
    horizontalPadding: 16
    verticalPadding: 6

    contentItem: Text {
        text: control.text
        font: control.font
        color: control.highlighted ? control.palette.highlightedText : control.palette.buttonText
        opacity: control.enabled ? 1 : 0.4
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    background: Rectangle {
        implicitWidth: 64
        implicitHeight: 34
        radius: height / 2
        color: control.highlighted ? control.palette.highlight
             : control.down || control.checked ? control.palette.mid : control.palette.button
        opacity: !control.enabled ? 0.4 : control.flat && !control.hovered && !control.down ? 0
               : control.hovered && !control.down ? 0.85 : 1
        Behavior on opacity { NumberAnimation { duration: 100 } }
    }
}
