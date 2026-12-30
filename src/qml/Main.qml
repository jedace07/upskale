pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import Upskale

// The main Kirigami application window
Kirigami.ApplicationWindow {
    id: root

    required property AppController controller
    readonly property bool wide: width >= Kirigami.Units.gridUnit * 50

    width: Kirigami.Units.gridUnit * 60
    height: Kirigami.Units.gridUnit * 40
    minimumWidth: Kirigami.Units.gridUnit * 34
    minimumHeight: Kirigami.Units.gridUnit * 30
    visible: true
    // Like KDE's viewers, the title names what is shown; the desktop appends the app's name
    title: root.controller.selectedName
    pageStack.initialPage: Kirigami.Page {
        title: qsTr("Upskale")
        padding: 0
        actions: [
            appActions.addImages,
            appActions.addFolder,
            settingsAction,
            diagnosticsAction
        ]
        footer: QQC2.ToolBar {
            position: QQC2.ToolBar.Footer
            padding: Kirigami.Units.largeSpacing

            StatusView {
                anchors.fill: parent
                controller: root.controller
                actions: appActions
            }
        }

        Workspace {
            anchors.fill: parent
            controller: root.controller
            actions: appActions
            wide: root.wide
        }
    }

    onWideChanged: {
        if (wide)
            settingsDrawer.close()
    }
    onClosing: controller.shutdown()

    AppActions {
        id: appActions

        controller: root.controller
        pickers: filePickers

        onSettingsRequested: settingsDrawer.open()
        onDiagnosticsRequested: diagnosticsDialog.open()
    }

    // Settings sit beside the content when there is room, and behind this action otherwise
    Kirigami.Action {
        id: settingsAction

        text: appActions.showSettings.text
        icon.name: appActions.showSettings.icon.name
        visible: !root.wide

        onTriggered: appActions.showSettings.trigger()
    }

    // Rarely needed, so it waits in the toolbar's overflow menu like other KDE apps' tools
    Kirigami.Action {
        id: diagnosticsAction

        text: appActions.showDiagnostics.text
        icon.name: appActions.showDiagnostics.icon.name
        displayHint: Kirigami.DisplayHint.AlwaysHide

        onTriggered: appActions.showDiagnostics.trigger()
    }

    FilePickers {
        id: filePickers

        controller: root.controller
    }

    Kirigami.OverlayDrawer {
        id: settingsDrawer

        objectName: "settingsDrawer"
        edge: Qt.RightEdge
        modal: true
        handleVisible: false
        interactive: !root.wide
        width: Math.min(
            Kirigami.Units.gridUnit * 20,
            root.width - Kirigami.Units.gridUnit * 2
        )
        leftPadding: 0
        rightPadding: 0
        topPadding: 0
        bottomPadding: 0
        contentItem: QQC2.ScrollView {
            id: drawerScroll

            contentWidth: availableWidth
            QQC2.ScrollBar.horizontal.policy: QQC2.ScrollBar.AlwaysOff

            SettingsForm {
                width: drawerScroll.availableWidth
                controller: root.controller
                actions: appActions
            }
        }
    }

    Kirigami.Dialog {
        id: diagnosticsDialog

        objectName: "diagnosticsDialog"
        title: qsTr("Diagnostics · Upskale %1").arg(Qt.application.version)
        preferredWidth: Kirigami.Units.gridUnit * 36
        preferredHeight: Kirigami.Units.gridUnit * 22
        padding: Kirigami.Units.largeSpacing
        standardButtons: QQC2.Dialog.Close
        customFooterActions: [appActions.retrySetup]

        DiagnosticsView {
            controller: root.controller
        }
    }

    Shortcut {
        sequences: [StandardKey.Open]
        enabled: appActions.addImages.enabled

        onActivated: appActions.addImages.trigger()
    }
}
