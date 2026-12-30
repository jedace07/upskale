import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Upskale

// The output preferences as a KDE form: labels beside their controls, grouped in sections
Kirigami.FormLayout {
    id: root

    required property AppController controller
    required property AppActions actions

    // Hints are as wide as the controls, so wrapping text never widens the form
    readonly property real hintWidth: Kirigami.Units.gridUnit * 12

    Kirigami.Separator {
        Kirigami.FormData.isSection: true
        Kirigami.FormData.label: qsTr("Size")
    }

    QQC2.ComboBox {
        objectName: "scalePresets"
        Kirigami.FormData.label: qsTr("Preset:")
        model: ScaleChoices.presetNames
        currentIndex: ScaleChoices.presetIndex(root.controller.outputScale)
        displayText: currentIndex >= 0 ? currentText : qsTr("Custom size")
        enabled: root.controller.canEdit

        onActivated: root.controller.outputScale =
            ScaleChoices.percents[currentIndex] / 100
    }

    QQC2.SpinBox {
        objectName: "scalePercent"
        Kirigami.FormData.label: qsTr("Scale (%):")
        from: 10
        to: 400
        value: Math.round(root.controller.outputScale * 100)
        editable: true
        enabled: root.controller.canEdit

        onValueModified: root.controller.outputScale = value / 100
    }

    QQC2.Label {
        Layout.maximumWidth: root.hintWidth
        text: ScaleChoices.describe(root.controller.outputScale)
        font: Kirigami.Theme.smallFont
        color: Kirigami.Theme.disabledTextColor
        wrapMode: Text.Wrap
    }

    Kirigami.Separator {
        Kirigami.FormData.isSection: true
        Kirigami.FormData.label: qsTr("Saving")
    }

    RowLayout {
        Kirigami.FormData.label: qsTr("Folder:")
        Layout.maximumWidth: root.hintWidth
        spacing: Kirigami.Units.smallSpacing

        OutputFolderField {
            Layout.fillWidth: true
            controller: root.controller
        }

        QQC2.Button {
            action: root.actions.chooseOutput
            display: QQC2.AbstractButton.IconOnly
            QQC2.ToolTip.text: text
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
        }
    }

    QQC2.Label {
        Layout.maximumWidth: root.hintWidth
        text: qsTr("Saved as PNG. Existing files are never overwritten.")
        font: Kirigami.Theme.smallFont
        color: Kirigami.Theme.disabledTextColor
        wrapMode: Text.Wrap
    }

    Kirigami.Separator {
        Kirigami.FormData.isSection: true
        Kirigami.FormData.label: qsTr("Tiling")
    }

    QQC2.ComboBox {
        Kirigami.FormData.label: qsTr("Tile size:")
        model: ScaleChoices.tileSizes.map(size => qsTr("%1 px").arg(size))
        currentIndex: ScaleChoices.tileSizes.indexOf(root.controller.tileSize)
        enabled: root.controller.canEdit

        onActivated: root.controller.tileSize = ScaleChoices.tileSizes[currentIndex]
    }

    QQC2.SpinBox {
        Kirigami.FormData.label: qsTr("Padding (px):")
        from: 0
        to: 128
        value: root.controller.padding
        enabled: root.controller.canEdit

        onValueModified: root.controller.padding = value
    }

    QQC2.Label {
        Layout.maximumWidth: root.hintWidth
        text: qsTr("Smaller tiles use less GPU memory. Padding hides seams between tiles.")
        font: Kirigami.Theme.smallFont
        color: Kirigami.Theme.disabledTextColor
        wrapMode: Text.Wrap
    }
}
