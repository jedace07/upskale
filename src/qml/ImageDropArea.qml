import QtQuick
import org.kde.kirigami as Kirigami
import Upskale

// Accepts images dropped anywhere over the window body and outlines it while dragging
DropArea {
    id: root

    required property AppController controller

    enabled: controller.canEdit

    onEntered: drag => {
        drag.accepted =
            drag.hasUrls || drag.formats.indexOf(root.controller.transferFormat) !== -1
    }
    onDropped: drop => {
        const hasTransfer = drop.formats.indexOf(root.controller.transferFormat) !== -1
        if (drop.hasUrls || hasTransfer) {
            root.controller.addDrop(
                drop.hasUrls ? drop.urls : [],
                drop.getDataAsString(root.controller.transferFormat)
            )
            drop.acceptProposedAction()
        }
    }

    Rectangle {
        anchors.fill: parent
        anchors.margins: Kirigami.Units.smallSpacing
        visible: root.containsDrag
        color: "transparent"
        border.width: 2
        border.color: Kirigami.Theme.highlightColor
    }
}
