import QtQuick
import QtQuick.Controls
import Upskale

// The output folder as editable text, read-only where the sandbox only allows picked folders
TextField {
    id: root
    required property AppController controller
    text: controller.outputDirectory
    enabled: controller.canEdit
    readOnly: controller.outputFolderOnly
    Accessible.name: qsTr("Output directory")
    selectByMouse: true
    onEditingFinished: {
        if (!readOnly)
            controller.outputDirectory = text;
    }
    // Show where the path starts while it is not being edited
    onTextChanged: {
        if (!activeFocus)
            cursorPosition = 0;
    }
    onActiveFocusChanged: {
        if (!activeFocus)
            cursorPosition = 0;
    }
}
