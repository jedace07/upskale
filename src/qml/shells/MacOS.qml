pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Upskale
import Upskale.Views

// The window for macOS, styled with Qt Quick's native macOS style and trailing inspector
ApplicationWindow {
    id: root
    required property AppController controller
    readonly property bool wide: width >= Tokens.gridUnit * 50
    width: Tokens.gridUnit * 62
    height: Tokens.gridUnit * 42
    minimumWidth: Tokens.gridUnit * 34
    minimumHeight: Tokens.gridUnit * 30
    visible: true
    title: root.controller.selectedName || qsTr("Upskale")

    // Align shared view spacing and status colors with Apple HIG tokens
    Binding {
        target: Tokens
        property: "smallSpacing"
        value: 4
    }
    Binding {
        target: Tokens
        property: "mediumSpacing"
        value: 8
    }
    Binding {
        target: Tokens
        property: "largeSpacing"
        value: 12
    }
    Binding {
        target: Tokens
        property: "positiveTextColor"
        value: Tokens.dark ? "#30d158" : "#248a3d"
    }
    Binding {
        target: Tokens
        property: "negativeTextColor"
        value: Tokens.dark ? "#ff453a" : "#d70015"
    }

    AppActions {
        id: appActions
        controller: root.controller
        pickers: filePickers
        onSettingsRequested: settingsDrawer.open()
        onDiagnosticsRequested: diagnosticsDialog.open()
    }
    menuBar: MenuBar {
        Menu {
            title: qsTr("File")
            MenuItem {
                action: appActions.addImages
            }
            MenuItem {
                action: appActions.addFolder
            }
            MenuSeparator {}
            MenuItem {
                action: appActions.openOutput
            }
        }
        Menu {
            title: qsTr("Edit")
            MenuItem {
                action: appActions.removeSelected
            }
            MenuItem {
                action: appActions.clearQueue
            }
        }
        Menu {
            title: qsTr("View")
            MenuItem {
                visible: !root.wide
                action: appActions.showSettings
            }
            MenuItem {
                action: appActions.showDiagnostics
            }
        }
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
    // Edge-to-edge split layout with hairline dividers matching macOS inspector windows
    Item {
        anchors.fill: parent
        RowLayout {
            anchors.fill: parent
            spacing: 0
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0
                ComparisonView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.margins: Tokens.largeSpacing
                    controller: root.controller
                    actions: appActions
                    showHeading: false
                }
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 1
                    visible: queuePanel.visible
                    color: root.palette.mid
                    opacity: 0.35
                }
                QueuePanel {
                    id: queuePanel
                    Layout.fillWidth: true
                    Layout.margins: Tokens.largeSpacing
                    visible: root.controller.queueCount > 0
                    controller: root.controller
                    actions: appActions
                }
            }
            Rectangle {
                Layout.fillHeight: true
                implicitWidth: 1
                visible: root.wide
                color: root.palette.mid
                opacity: 0.35
            }
            Loader {
                Layout.preferredWidth: Tokens.gridUnit * 16
                Layout.fillHeight: true
                active: root.wide
                visible: active
                sourceComponent: Item {
                    SettingsPanel {
                        anchors.fill: parent
                        anchors.margins: Tokens.largeSpacing
                        controller: root.controller
                        actions: appActions
                    }
                }
            }
        }
        ImageDropArea {
            anchors.fill: parent
            controller: root.controller
        }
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
