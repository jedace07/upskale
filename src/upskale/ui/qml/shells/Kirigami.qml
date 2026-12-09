pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import Upskale
import Upskale.Views
import "kde"

// The window where Kirigami belongs to the running Qt, as in the KDE Flatpak runtime
Kirigami.ApplicationWindow {
    id: root
    required property AppController controller
    readonly property bool wide: width >= Tokens.gridUnit * 50
    width: Tokens.gridUnit * 60
    height: Tokens.gridUnit * 40
    minimumWidth: Tokens.gridUnit * 34
    minimumHeight: Tokens.gridUnit * 30
    visible: true
    // Like KDE's viewers, the title names what is shown; the desktop appends the app's name
    title: root.controller.selectedName

    // The shared views color text through palette, which Kirigami's color scheme does not set
    palette.window: Kirigami.Theme.backgroundColor
    palette.windowText: Kirigami.Theme.textColor
    palette.text: Kirigami.Theme.textColor
    palette.placeholderText: Kirigami.Theme.disabledTextColor
    palette.highlight: Kirigami.Theme.highlightColor
    palette.highlightedText: Kirigami.Theme.highlightedTextColor

    // The shared views size and color themselves through Tokens, so hand them Kirigami's values
    Binding {
        target: Tokens
        property: "gridUnit"
        value: Kirigami.Units.gridUnit
    }
    Binding {
        target: Tokens
        property: "smallSpacing"
        value: Kirigami.Units.smallSpacing
    }
    Binding {
        target: Tokens
        property: "mediumSpacing"
        value: Kirigami.Units.mediumSpacing
    }
    Binding {
        target: Tokens
        property: "largeSpacing"
        value: Kirigami.Units.largeSpacing
    }
    Binding {
        target: Tokens
        property: "positiveTextColor"
        value: Kirigami.Theme.positiveTextColor
    }
    Binding {
        target: Tokens
        property: "negativeTextColor"
        value: Kirigami.Theme.negativeTextColor
    }
    Binding {
        target: Tokens
        property: "smallFont"
        value: Kirigami.Theme.smallFont
    }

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
    pageStack.initialPage: Kirigami.Page {
        title: qsTr("Upskale")
        padding: 0
        actions: [appActions.addImages, appActions.addFolder, settingsAction, diagnosticsAction]
        KdeWorkspace {
            anchors.fill: parent
            controller: root.controller
            actions: appActions
            wide: root.wide
        }
        footer: QQC2.ToolBar {
            position: QQC2.ToolBar.Footer
            padding: Kirigami.Units.largeSpacing
            StatusView {
                anchors.fill: parent
                controller: root.controller
                actions: appActions
            }
        }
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
        width: Math.min(Tokens.gridUnit * 20, root.width - Tokens.gridUnit * 2)
        leftPadding: 0
        rightPadding: 0
        topPadding: 0
        bottomPadding: 0
        contentItem: QQC2.ScrollView {
            id: drawerScroll
            contentWidth: availableWidth
            QQC2.ScrollBar.horizontal.policy: QQC2.ScrollBar.AlwaysOff
            KdeSettings {
                width: drawerScroll.availableWidth
                controller: root.controller
                actions: appActions
            }
        }
    }
    onWideChanged: {
        if (wide)
            settingsDrawer.close();
    }
    Kirigami.Dialog {
        id: diagnosticsDialog
        objectName: "diagnosticsDialog"
        title: qsTr("Diagnostics · Upskale %1").arg(Qt.application.version)
        preferredWidth: Tokens.gridUnit * 36
        preferredHeight: Tokens.gridUnit * 22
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
    onClosing: controller.shutdown()
}
