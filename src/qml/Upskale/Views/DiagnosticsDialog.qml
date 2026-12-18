pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import Upskale

// Modal diagnostics dialog shared by the desktop shells without Kirigami
Dialog {
    id: root
    required property AppController controller
    required property AppActions actions
    objectName: "diagnosticsDialog"
    title: qsTr("Diagnostics · Upskale %1").arg(Qt.application.version)
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(Tokens.gridUnit * 38, parent ? parent.width - Tokens.gridUnit * 4 :
                                                   Tokens.gridUnit * 38)
    height: Math.min(Tokens.gridUnit * 22, parent ? parent.height - Tokens.gridUnit * 4 :
                                                    Tokens.gridUnit * 22)
    padding: Tokens.largeSpacing
    contentItem: ScrollView {
        clip: true
        DiagnosticsView {
            controller: root.controller
        }
    }
    footer: DialogButtonBox {
        alignment: Qt.AlignRight
        Button {
            objectName: "retrySetupButton"
            action: root.actions.retrySetup
            DialogButtonBox.buttonRole: DialogButtonBox.ActionRole
        }
        Button {
            text: qsTr("Close")
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            onClicked: root.close()
        }
    }
}
