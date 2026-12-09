import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Upskale

// Batch status and the commands that run it, without a background of its own
RowLayout {
    id: root
    required property AppController controller
    required property AppActions actions
    spacing: Tokens.largeSpacing
    ColumnLayout {
        Layout.fillWidth: true
        spacing: Tokens.smallSpacing
        Label {
            Layout.fillWidth: true
            text: root.controller.statusText
            color: root.controller.hasError ? Tokens.negativeTextColor : palette.windowText
            wrapMode: Text.WordWrap
            maximumLineCount: 3
            elide: Text.ElideRight
            Accessible.role: Accessible.StaticText
        }
        Label {
            Layout.fillWidth: true
            visible: root.controller.cpuOnly && root.controller.outputScale > 1
            text: qsTr("No GPU is available, so upscaling runs on the CPU and takes longer.")
            color: palette.placeholderText
            font: Tokens.smallFont
            wrapMode: Text.WordWrap
        }
        ProgressBar {
            Layout.fillWidth: true
            Layout.maximumWidth: Tokens.gridUnit * 22
            value: root.controller.progress
            indeterminate: root.controller.indeterminate
            visible: root.controller.busy || value > 0
            Accessible.name: qsTr("Batch progress")
        }
    }
    ToolButton {
        action: root.actions.openOutput
        display: AbstractButton.IconOnly
        ToolTip.text: text
        ToolTip.visible: hovered
    }
    Button {
        action: root.actions.cancel
        visible: root.controller.busy
    }
    Button {
        objectName: "upscaleButton"
        action: root.actions.start
        // Some styles tint a highlighted button's icon too faintly to see
        display: AbstractButton.TextOnly
        highlighted: true
    }
}
