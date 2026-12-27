import QtQuick
import org.kde.kirigami as Kirigami
import Upskale

// Accepts images dropped anywhere over the window body and outlines it while dragging
DropArea {
    id: root
    required property AppController controller
    enabled: controller.canEdit
    onEntered: drag => {
        drag.accepted = drag.hasUrls;
    }
    onDropped: drop => {
        if (drop.hasUrls) {
            root.controller.addDrop(drop.urls, drop.getDataAsString(
                                        root.controller.transferFormat));
            drop.acceptProposedAction();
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
