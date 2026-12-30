import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import Upskale

// The worker's log shown inside the diagnostics dialog
QQC2.TextArea {
    required property AppController controller

    text: controller.diagnostics || qsTr("No diagnostics yet.")
    readOnly: true
    selectByMouse: true
    wrapMode: TextEdit.WrapAnywhere
    font.pointSize: Kirigami.Theme.smallFont.pointSize
    Accessible.name: qsTr("Runtime diagnostics")
}
