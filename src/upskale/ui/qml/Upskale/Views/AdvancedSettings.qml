import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Upskale

ColumnLayout {
    id: root
    required property AppController controller
    spacing: Tokens.largeSpacing
    Label {
        text: qsTr("Tile size")
    }
    ComboBox {
        Layout.fillWidth: true
        readonly property var sizes: [32, 64, 128, 256, 512]
        model: sizes
        currentIndex: sizes.indexOf(root.controller.tileSize)
        enabled: root.controller.canEdit
        Accessible.name: qsTr("Tile size in pixels")
        onActivated: root.controller.tileSize = sizes[currentIndex]
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("Smaller tiles use less GPU memory.")
        color: palette.placeholderText
        font: Tokens.smallFont
        wrapMode: Text.WordWrap
    }
    Label {
        text: qsTr("Tile padding")
    }
    SpinBox {
        Layout.fillWidth: true
        from: 0
        to: 128
        value: root.controller.padding
        enabled: root.controller.canEdit
        Accessible.name: qsTr("Tile padding in pixels")
        onValueModified: root.controller.padding = value
    }
}
