pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Upskale
import Upskale.Views

// The window for non-KDE Linux desktops, styled with Qt Quick's Fusion style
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
        onDiagnosticsRequested: diagnosticsDialog.open()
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
    DiagnosticsDialog {
        id: diagnosticsDialog
        controller: root.controller
        actions: appActions
    }
    Shortcut {
        sequences: [StandardKey.Open]
        enabled: appActions.addImages.enabled
        onActivated: appActions.addImages.trigger()
    }
    onClosing: controller.shutdown()
}
