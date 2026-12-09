pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Upskale
import Upskale.Views

// The window's body the KDE way: panes edge to edge, split by separators instead of boxed
Item {
    id: root
    required property AppController controller
    required property AppActions actions
    required property bool wide
    RowLayout {
        anchors.fill: parent
        spacing: 0
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // The image sits on the view background, as in other KDE image viewers
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Kirigami.Theme.colorSet: Kirigami.Theme.View
                Kirigami.Theme.inherit: false
                color: Kirigami.Theme.backgroundColor
                ComparisonView {
                    anchors.fill: parent
                    anchors.margins: Kirigami.Units.largeSpacing
                    controller: root.controller
                    actions: root.actions
                    showHeading: false
                    placeholder: Kirigami.PlaceholderMessage {
                        icon.name: "document-import"
                        text: qsTr("No images added")
                        explanation: qsTr(
                                         "Drop images here or choose files to upscale. PNG, JPEG, WebP, TIFF and BMP are supported.")
                        helpfulAction: root.actions.addImages
                    }
                }
            }
            Kirigami.Separator {
                Layout.fillWidth: true
                visible: queue.visible
            }
            QueuePanel {
                id: queue
                Layout.fillWidth: true
                Layout.margins: Kirigami.Units.largeSpacing
                visible: root.controller.queueCount > 0
                controller: root.controller
                actions: root.actions
            }
        }
        Kirigami.Separator {
            Layout.fillHeight: true
            visible: root.wide
        }
        QQC2.ScrollView {
            id: sidebar
            Layout.preferredWidth: Kirigami.Units.gridUnit * 20
            Layout.fillHeight: true
            visible: root.wide
            contentWidth: availableWidth
            QQC2.ScrollBar.horizontal.policy: QQC2.ScrollBar.AlwaysOff
            KdeSettings {
                width: sidebar.availableWidth
                controller: root.controller
                actions: root.actions
            }
        }
    }
    ImageDropArea {
        anchors.fill: parent
        controller: root.controller
    }
}
