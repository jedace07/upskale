import QtQuick
import QtQuick.Controls as QQC2
import Upskale

// The output folder as editable text
QQC2.TextField {
    id: root

    required property AppController controller

    text: controller.outputDirectory
    enabled: controller.canEdit
    Accessible.name: qsTr("Output directory")
    selectByMouse: true

    onTextEdited: controller.outputDirectory = text
    onEditingFinished: controller.outputDirectory = text
    // Show where the path starts while it is not being edited
    onTextChanged: {
        if (!activeFocus)
            cursorPosition = 0
    }
    onActiveFocusChanged: {
        if (!activeFocus)
            cursorPosition = 0
    }
}
