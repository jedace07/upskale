pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Upskale

ColumnLayout {
    id: root
    required property AppController controller
    required property AppActions actions
    spacing: Kirigami.Units.smallSpacing
    RowLayout {
        Layout.fillWidth: true
        Kirigami.Heading {
            Layout.fillWidth: true
            level: 4
            elide: Text.ElideRight
            text: qsTr("Images · %1").arg(root.controller.queueCount)
        }
        QQC2.ToolButton {
            action: root.actions.removeSelected
            display: QQC2.AbstractButton.IconOnly
            QQC2.ToolTip.text: text
            QQC2.ToolTip.visible: hovered
        }
        QQC2.ToolButton {
            action: root.actions.clearQueue
        }
    }
    ListView {
        id: images
        objectName: "imageQueue"
        Layout.fillWidth: true
        Layout.preferredHeight: Kirigami.Units.gridUnit * 6 + Kirigami.Units.largeSpacing * 2
        orientation: ListView.Horizontal
        spacing: Kirigami.Units.largeSpacing
        clip: true
        reuseItems: true
        activeFocusOnTab: true
        keyNavigationEnabled: false
        Accessible.name: qsTr("Image queue. Use arrow keys to select an image.")
        model: root.controller.queueModel
        currentIndex: root.controller.selectedIndex
        Keys.onRightPressed: root.controller.select(Math.min(root.controller.queueCount - 1,
                                                             root.controller.selectedIndex + 1))
        Keys.onLeftPressed: root.controller.select(Math.max(0, root.controller.selectedIndex - 1))
        Keys.onDeletePressed: root.controller.removeSelected()
        onCurrentIndexChanged: positionViewAtIndex(currentIndex, ListView.Contain)
        delegate: QueueDelegate {
            height: Kirigami.Units.gridUnit * 6
            highlighted: index === root.controller.selectedIndex
            onChosen: row => root.controller.select(row)
        }
        QQC2.ScrollBar.horizontal: QQC2.ScrollBar {}
    }
}
