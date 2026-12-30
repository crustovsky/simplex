import QtQuick
import QtQuick.Templates as T

// A handle that can be seen and caught: it stays while the list is longer than the
// page, and widens under the pointer. Basic's is a 2 px line that shows only in motion.
T.ScrollBar {
    id: control
    readonly property bool wide: control.hovered || control.pressed
    implicitWidth: Math.max(implicitBackgroundWidth, implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight, implicitContentHeight + topPadding + bottomPadding)
    padding: 2
    visible: control.policy !== T.ScrollBar.AlwaysOff && control.size < 1
    // Never shorter than 32 px, however long the list.
    minimumSize: Math.min(1, 32 / Math.max(1, control.vertical ? control.availableHeight : control.availableWidth))

    contentItem: Rectangle {
        implicitWidth: control.wide ? 8 : 5
        implicitHeight: control.wide ? 8 : 5
        radius: Math.min(width, height) / 2
        color: control.palette.windowText
        opacity: control.pressed ? 0.7 : control.hovered ? 0.55 : control.active ? 0.45 : 0.25
        Behavior on implicitWidth { NumberAnimation { duration: 100 } }
        Behavior on implicitHeight { NumberAnimation { duration: 100 } }
        Behavior on opacity { NumberAnimation { duration: 150 } }
    }
}
