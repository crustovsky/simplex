import QtQuick
import QtQuick.Controls.impl
import Simplex

// One of the line icons in data/icons, drawn in a single colour.
ColorImage {
    property string name
    property real size: 22
    width: size
    height: size
    source: name ? "qrc:/icons/" + name + ".svg" : ""
    sourceSize: Qt.size(Math.ceil(size * Theme.pixelRatio), Math.ceil(size * Theme.pixelRatio))
    color: Theme.text
}
