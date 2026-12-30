import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Upskale

// Batch status and the commands that run it
RowLayout {
    id: root

    required property AppController controller
    required property AppActions actions

    spacing: Kirigami.Units.largeSpacing

    ColumnLayout {
        Layout.fillWidth: true
        spacing: Kirigami.Units.smallSpacing

        QQC2.Label {
            Layout.fillWidth: true
            text: root.controller.statusText
            color:
                root.controller.hasError
                    ? Kirigami.Theme.negativeTextColor
                    : Kirigami.Theme.textColor
            wrapMode: Text.WordWrap
            maximumLineCount: 3
            elide: Text.ElideRight
            Accessible.role: Accessible.StaticText
        }

        QQC2.Label {
            Layout.fillWidth: true
            visible: root.controller.cpuOnly && root.controller.outputScale > 1
            text: qsTr("No GPU is available, so upscaling runs on the CPU and takes longer.")
            color: Kirigami.Theme.disabledTextColor
            font: Kirigami.Theme.smallFont
            wrapMode: Text.WordWrap
        }

        QQC2.ProgressBar {
            Layout.fillWidth: true
            Layout.maximumWidth: Kirigami.Units.gridUnit * 22
            value: root.controller.progress
            indeterminate: root.controller.indeterminate
            visible: root.controller.busy || value > 0
            Accessible.name: qsTr("Batch progress")
        }
    }

    QQC2.ToolButton {
        action: root.actions.openOutput
        display: QQC2.AbstractButton.IconOnly
        QQC2.ToolTip.text: text
        QQC2.ToolTip.visible: hovered
    }

    QQC2.Button {
        action: root.actions.cancel
        visible: root.controller.busy
    }

    QQC2.Button {
        objectName: "upscaleButton"
        action: root.actions.start
        // Some styles tint a highlighted button's icon too faintly to see
        display: QQC2.AbstractButton.TextOnly
        highlighted: true
    }
}
