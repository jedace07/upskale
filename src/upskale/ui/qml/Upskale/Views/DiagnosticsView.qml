import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Upskale

// The worker's log and a way to rerun setup, without a container of its own
ColumnLayout {
    id: root
    required property AppController controller
    required property AppActions actions
    spacing: Tokens.largeSpacing
    ScrollView {
        Layout.fillWidth: true
        Layout.fillHeight: true
        TextArea {
            text: root.controller.diagnostics || qsTr("No diagnostics yet.")
            readOnly: true
            selectByMouse: true
            wrapMode: TextEdit.WrapAnywhere
            font.pointSize: Tokens.smallFont.pointSize
            Accessible.name: qsTr("Runtime diagnostics")
        }
    }
    Button {
        objectName: "retrySetupButton"
        Layout.alignment: Qt.AlignRight
        action: root.actions.retrySetup
    }
}
