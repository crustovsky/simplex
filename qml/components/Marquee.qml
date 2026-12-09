import QtQuick
import Simplex

// One line of text. When it fits it is centred and still; when it is too long it
// waits a moment, slides to the left until it has come round again, and repeats.
Item {
    id: root
    property alias text: first.text
    property alias color: first.color
    property alias font: first.font
    readonly property bool overflowing: first.implicitWidth > width
    readonly property real gap: 48
    implicitHeight: first.implicitHeight
    clip: true

    Row {
        id: strip
        x: root.overflowing ? 0 : (root.width - first.implicitWidth) / 2
        spacing: root.gap
        Text { id: first }
        Text {
            // The second copy follows the first, so the loop has no jump.
            visible: root.overflowing
            text: first.text
            color: first.color
            font: first.font
        }
    }

    SequentialAnimation {
        id: slide
        running: root.overflowing && root.visible
        loops: Animation.Infinite
        PauseAnimation { duration: 2500 }
        NumberAnimation {
            target: strip
            property: "x"
            from: 0
            to: -(first.implicitWidth + root.gap)
            duration: (first.implicitWidth + root.gap) * 28 // about 36 px a second
        }
    }
    // A new text, or a text that now fits, starts from the left edge again.
    onTextChanged: restart()
    onOverflowingChanged: restart()
    function restart() {
        slide.stop()
        strip.x = Qt.binding(() => root.overflowing ? 0 : (root.width - first.implicitWidth) / 2)
        if (root.overflowing && root.visible)
            slide.start()
    }
}
