pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Upskale
import Upskale.Views

// The window for Qt without Kirigami: Windows, macOS and development runs
ApplicationWindow {
    id: root
    required property AppController controller
    readonly property bool wide: width >= Tokens.gridUnit * 50
    width: Tokens.gridUnit * 60
    height: Tokens.gridUnit * 40
    minimumWidth: Tokens.gridUnit * 34
    minimumHeight: Tokens.gridUnit * 30
    visible: true
    // The title names what is shown; on Linux the desktop appends the app's name
    title: root.controller.selectedName || qsTr("Upskale")
    AppActions {
        id: appActions
        controller: root.controller
        pickers: filePickers
        onSettingsRequested: settingsDrawer.open()
        onDiagnosticsRequested: diagnosticsDrawer.open()
    }
    header: ToolBar {
        leftPadding: Tokens.largeSpacing
        rightPadding: Tokens.largeSpacing
        RowLayout {
            anchors.fill: parent
            spacing: Tokens.smallSpacing
            ToolButton {
                action: appActions.addImages
            }
            ToolButton {
                action: appActions.addFolder
            }
            Item {
                Layout.fillWidth: true
            }
            ToolButton {
                action: appActions.showDiagnostics
            }
            ToolButton {
                visible: !root.wide
                action: appActions.showSettings
            }
        }
    }
    Workspace {
        anchors.fill: parent
        controller: root.controller
        actions: appActions
        wide: root.wide
    }
    footer: ToolBar {
        position: ToolBar.Footer
        padding: Tokens.largeSpacing
        StatusView {
            anchors.fill: parent
            controller: root.controller
            actions: appActions
        }
    }
    FilePickers {
        id: filePickers
        controller: root.controller
    }
    Drawer {
        id: settingsDrawer
        objectName: "settingsDrawer"
        edge: Qt.RightEdge
        width: Math.min(Tokens.gridUnit * 18, root.width - Tokens.gridUnit * 2)
        height: root.height
        interactive: !root.wide
        SettingsPanel {
            anchors.fill: parent
            anchors.margins: Tokens.largeSpacing
            controller: root.controller
            actions: appActions
        }
    }
    onWideChanged: {
        if (wide)
            settingsDrawer.close();
    }
    Drawer {
        id: diagnosticsDrawer
        objectName: "diagnosticsDrawer"
        edge: Qt.BottomEdge
        width: root.width
        height: Math.min(Tokens.gridUnit * 18, root.height * 0.5)
        interactive: false
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: Tokens.largeSpacing
            spacing: Tokens.largeSpacing
            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Diagnostics · Upskale %1").arg(Qt.application.version)
                    font.pointSize: Application.font.pointSize * 1.3
                    Accessible.role: Accessible.Heading
                }
                Button {
                    objectName: "retrySetupButton"
                    action: appActions.retrySetup
                }
                ToolButton {
                    icon.name: "dialog-close"
                    text: qsTr("Close diagnostics")
                    display: AbstractButton.IconOnly
                    ToolTip.text: text
                    ToolTip.visible: hovered
                    onClicked: diagnosticsDrawer.close()
                }
            }
            ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                DiagnosticsView {
                    controller: root.controller
                }
            }
        }
    }
    Shortcut {
        sequences: [StandardKey.Open]
        enabled: appActions.addImages.enabled
        onActivated: appActions.addImages.trigger()
    }
    onClosing: controller.shutdown()
}
