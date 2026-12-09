pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Upskale

// Output preferences without a container, so each shell frames them its own way
ScrollView {
    id: root
    required property AppController controller
    required property AppActions actions
    // Fixed, because the content width follows the panel's own width
    implicitWidth: Tokens.gridUnit * 15
    contentWidth: availableWidth
    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
    ColumnLayout {
        width: root.availableWidth
        spacing: Tokens.largeSpacing
        ScaleSettings {
            Layout.fillWidth: true
            controller: root.controller
        }
        MenuSeparator {
            Layout.fillWidth: true
        }
        SectionHeading {
            text: qsTr("Save to")
        }
        TextField {
            Layout.fillWidth: true
            text: root.controller.outputDirectory
            enabled: root.controller.canEdit
            readOnly: root.controller.outputFolderOnly
            Accessible.name: qsTr("Output directory")
            selectByMouse: true
            onEditingFinished: {
                if (!readOnly)
                    root.controller.outputDirectory = text;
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
        Button {
            Layout.fillWidth: true
            action: root.actions.chooseOutput
        }
        Label {
            Layout.fillWidth: true
            text: qsTr("Saved as PNG. Existing files are never overwritten.")
            color: palette.placeholderText
            font: Tokens.smallFont
            wrapMode: Text.WordWrap
        }
        Switch {
            id: advanced
            Layout.fillWidth: true
            text: qsTr("Advanced settings")
            enabled: root.controller.canEdit
        }
        Loader {
            Layout.fillWidth: true
            active: advanced.checked
            sourceComponent: AdvancedSettings {
                controller: root.controller
            }
        }
    }
}
