pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Upskale

// The window's body: preview, queue and, when there is room, the settings beside them
Item {
    id: root
    required property AppController controller
    required property AppActions actions
    required property bool wide
    RowLayout {
        anchors.fill: parent
        anchors.margins: Tokens.largeSpacing * 2
        spacing: Tokens.largeSpacing * 2
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Tokens.largeSpacing * 2
            Frame {
                Layout.fillWidth: true
                Layout.fillHeight: true
                ComparisonView {
                    anchors.fill: parent
                    controller: root.controller
                    actions: root.actions
                }
            }
            QueuePanel {
                Layout.fillWidth: true
                visible: root.controller.queueCount > 0
                controller: root.controller
                actions: root.actions
            }
        }
        Loader {
            Layout.preferredWidth: Tokens.gridUnit * 15
            Layout.fillHeight: true
            active: root.wide
            visible: active
            sourceComponent: Frame {
                SettingsPanel {
                    anchors.fill: parent
                    controller: root.controller
                    actions: root.actions
                }
            }
        }
    }
    ImageDropArea {
        anchors.fill: parent
        controller: root.controller
    }
}
