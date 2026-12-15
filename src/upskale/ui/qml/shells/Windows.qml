pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Upskale
import Upskale.Views

// The window for Windows, styled with Qt Quick's FluentWinUI3 style
ApplicationWindow {
    id: root
    required property AppController controller
    readonly property bool wide: width >= Tokens.gridUnit * 50
    width: Tokens.gridUnit * 62
    height: Tokens.gridUnit * 42
    minimumWidth: Tokens.gridUnit * 34
    minimumHeight: Tokens.gridUnit * 30
    visible: true
    title: root.controller.selectedName ? qsTr("%1 — Upskale").arg(root.controller.selectedName) :
                                          qsTr("Upskale")

    // Align shared view spacing and status colors with WinUI 3 tokens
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
        value: Tokens.dark ? "#6ccb5f" : "#0f7b0f"
    }
    Binding {
        target: Tokens
        property: "negativeTextColor"
        value: Tokens.dark ? "#ff99a4" : "#c42b1c"
    }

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
    Item {
        anchors.fill: parent
        RowLayout {
            anchors.fill: parent
            anchors.margins: Tokens.largeSpacing
            spacing: Tokens.largeSpacing
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: Tokens.largeSpacing
                Frame {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    padding: Tokens.largeSpacing
                    ComparisonView {
                        anchors.fill: parent
                        controller: root.controller
                        actions: appActions
                        showHeading: false
                    }
                }
                Frame {
                    Layout.fillWidth: true
                    visible: root.controller.queueCount > 0
                    padding: Tokens.largeSpacing
                    QueuePanel {
                        anchors.fill: parent
                        controller: root.controller
                        actions: appActions
                    }
                }
            }
            Loader {
                Layout.preferredWidth: Tokens.gridUnit * 16
                Layout.fillHeight: true
                active: root.wide
                visible: active
                sourceComponent: Frame {
                    padding: Tokens.largeSpacing
                    SettingsPanel {
                        anchors.fill: parent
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
