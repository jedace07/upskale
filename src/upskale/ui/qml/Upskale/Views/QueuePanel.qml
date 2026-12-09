pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Upskale

ColumnLayout {
    id: root
    required property AppController controller
    required property AppActions actions
    spacing: Tokens.smallSpacing
    RowLayout {
        Layout.fillWidth: true
        SectionHeading {
            Layout.fillWidth: true
            text: qsTr("Images · %1").arg(root.controller.queueCount)
        }
        ToolButton {
            action: root.actions.addFolder
        }
        ToolButton {
            action: root.actions.removeSelected
            display: AbstractButton.IconOnly
            ToolTip.text: text
            ToolTip.visible: hovered
        }
        ToolButton {
            action: root.actions.clearQueue
        }
    }
    ListView {
        id: images
        objectName: "imageQueue"
        Layout.fillWidth: true
        Layout.preferredHeight: Tokens.gridUnit * 6 + Tokens.largeSpacing * 2
        orientation: ListView.Horizontal
        spacing: Tokens.largeSpacing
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
            height: Tokens.gridUnit * 6
            highlighted: index === root.controller.selectedIndex
            onChosen: row => root.controller.select(row)
        }
        ScrollBar.horizontal: ScrollBar {}
    }
}
