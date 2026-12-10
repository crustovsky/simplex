import QtQuick
import Simplex

// One line of text. When it fits it stands still. When it is too long it is cut off
// with an ellipsis until it is "active", and then it waits a moment, slides to the
// left until it has come round again, and repeats.
Item {
    id: root
    property alias text: first.text
    property alias color: first.color
    property alias font: first.font
    property bool centered: false
    property bool active: true   // lists pass "hovered" here, so only one row moves
    property int pause: 2500     // before each round
    readonly property bool overflowing: first.implicitWidth > width + 0.5
    // Not while the window is hidden to the tray.
    readonly property bool scrolling: overflowing && active && visible && Window.window !== null && Window.window.visible
    readonly property real gap: 40
    implicitHeight: first.implicitHeight
    implicitWidth: first.implicitWidth
    clip: true

    // At rest: the plain line, cut off if it must be.
    Text {
        visible: !root.scrolling
        width: root.width
        text: first.text
        color: first.color
        font: first.font
        elide: Text.ElideRight
        horizontalAlignment: root.centered ? Text.AlignHCenter : Text.AlignLeft
    }
    Row {
        id: strip
        visible: root.scrolling
        spacing: root.gap
        Text { id: first }
        Text {
            // The second copy follows the first, so the loop has no jump.
            text: first.text
            color: first.color
            font: first.font
        }
    }

    SequentialAnimation {
        id: slide
        running: root.scrolling
        loops: Animation.Infinite
        PauseAnimation { duration: root.pause }
        NumberAnimation {
            target: strip
            property: "x"
            from: 0
            to: -(first.implicitWidth + root.gap)
            duration: (first.implicitWidth + root.gap) * 28 // about 36 px a second
        }
    }
    // A new text, or a stop, starts from the left edge again.
    onTextChanged: if (scrolling) slide.restart()
    onScrollingChanged: strip.x = 0
}
