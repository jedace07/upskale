import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Upskale

ColumnLayout {
    id: root
    required property AppController controller
    spacing: Tokens.largeSpacing

    SectionHeading {
        text: qsTr("Output size")
    }
    ComboBox {
        objectName: "scalePresets"
        Layout.fillWidth: true
        model: ScaleChoices.presetNames
        currentIndex: ScaleChoices.presetIndex(root.controller.outputScale)
        displayText: currentIndex >= 0 ? currentText : qsTr("Custom size")
        enabled: root.controller.canEdit
        Accessible.name: qsTr("Output size preset")
        onActivated: root.controller.outputScale = ScaleChoices.percents[currentIndex] / 100
    }
    RowLayout {
        Layout.fillWidth: true
        Label {
            Layout.fillWidth: true
            text: qsTr("Scale (%)")
        }
        SpinBox {
            objectName: "scalePercent"
            from: 10
            to: 400
            stepSize: 1
            value: Math.round(root.controller.outputScale * 100)
            editable: true
            enabled: root.controller.canEdit
            Accessible.name: qsTr("Output scale percent")
            onValueModified: root.controller.outputScale = value / 100
        }
    }
    Label {
        Layout.fillWidth: true
        text: ScaleChoices.describe(root.controller.outputScale)
        color: palette.placeholderText
        font: Tokens.smallFont
        wrapMode: Text.WordWrap
    }
}
