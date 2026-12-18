import QtQuick
import QtQuick.Controls
import Upskale

// The worker's log; each shell scrolls it and offers the retry action its own way
TextArea {
    required property AppController controller
    text: controller.diagnostics || qsTr("No diagnostics yet.")
    readOnly: true
    selectByMouse: true
    wrapMode: TextEdit.WrapAnywhere
    font.pointSize: Tokens.smallFont.pointSize
    Accessible.name: qsTr("Runtime diagnostics")
}
