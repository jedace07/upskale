pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import Upskale

// Every command the window offers, shared so each shell can place them its own way
QtObject {
    id: root

    required property AppController controller
    required property FilePickers pickers
    readonly property Action addImages: Action {
        text: qsTr("Add images")
        icon.name: "list-add"
        enabled: root.controller.canEdit

        onTriggered: root.pickers.choose("images")
    }
    readonly property Action addFolder: Action {
        text: qsTr("Add folder")
        icon.name: "folder-add"
        enabled: root.controller.canEdit

        onTriggered: root.pickers.choose("inputFolder")
    }
    readonly property Action chooseOutput: Action {
        text: qsTr("Choose folder")
        icon.name: "document-open-folder"
        enabled: root.controller.canEdit

        onTriggered: root.pickers.choose("outputFolder")
    }
    readonly property Action openOutput: Action {
        text: qsTr("Open output folder")
        icon.name: "folder-open"

        onTriggered: root.controller.openOutput()
    }
    readonly property Action start: Action {
        text: {
            const count = root.controller.queueCount
            if (root.controller.outputScale < 1)
                return count > 1
                    ? qsTr("Downscale %1 images").arg(count)
                    : qsTr("Downscale image")
            if (root.controller.outputScale === 1)
                return count > 1
                    ? qsTr("Resize %1 images").arg(count)
                    : qsTr("Resize image")
            return count > 1
                ? qsTr("Upscale %1 images").arg(count)
                : qsTr("Upscale image")
        }
        icon.name: "media-playback-start"
        enabled: root.controller.canStart

        onTriggered: root.controller.startBatch()
    }
    readonly property Action cancel: Action {
        text: qsTr("Cancel")
        icon.name: "process-stop"
        enabled: root.controller.busy

        onTriggered: root.controller.cancel()
    }
    readonly property Action removeSelected: Action {
        text: qsTr("Remove selected image")
        icon.name: "edit-delete"
        enabled: root.controller.canEdit && root.controller.selectedIndex >= 0

        onTriggered: root.controller.removeSelected()
    }
    readonly property Action clearQueue: Action {
        text: qsTr("Clear")
        icon.name: "edit-clear-all"
        enabled: root.controller.canEdit && root.controller.queueCount > 0

        onTriggered: root.controller.clearQueue()
    }
    readonly property Action retrySetup: Action {
        text: qsTr("Retry setup")
        icon.name: "view-refresh"
        enabled: !root.controller.busy

        onTriggered: root.controller.prepare()
    }
    readonly property Action showSettings: Action {
        text: qsTr("Settings")
        icon.name: "configure"

        onTriggered: root.settingsRequested()
    }
    readonly property Action showDiagnostics: Action {
        text: qsTr("Diagnostics")
        icon.name: "help-about"

        onTriggered: root.diagnosticsRequested()
    }

    signal settingsRequested
    signal diagnosticsRequested
}
