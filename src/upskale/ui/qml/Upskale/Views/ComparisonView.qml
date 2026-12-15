pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Upskale

// The selected image with its result, without a container so each shell frames it its own way
ColumnLayout {
    id: root
    required property AppController controller
    required property AppActions actions
    readonly property bool hasImage: controller.selectedIndex >= 0
    readonly property bool hasResult: controller.hasResult

    // The Fusion shell titles its framed preview; other shells show it edge to edge or in a clean stage
    property bool showHeading: true

    // What fills the view before any image is added
    property Component placeholder: EmptyState {
        actions: root.actions
    }

    spacing: Tokens.largeSpacing
    implicitHeight: Tokens.gridUnit * 18
    RowLayout {
        Layout.fillWidth: true
        visible: root.showHeading
        SectionHeading {
            text: qsTr("Preview")
        }
        Item {
            Layout.fillWidth: true
        }
        Label {
            visible: root.hasImage
            text: root.controller.selectedName
            color: palette.placeholderText
            font: Tokens.smallFont
            elide: Text.ElideMiddle
            Layout.maximumWidth: root.width * 0.6
        }
    }
    Item {
        id: viewport
        Layout.fillWidth: true
        Layout.fillHeight: true
        Loader {
            anchors.centerIn: parent
            width: Math.min(parent.width, Tokens.gridUnit * 24)
            active: !root.hasImage
            sourceComponent: root.placeholder
        }
        Item {
            id: frame
            objectName: "comparisonFrame"
            readonly property real aspect: root.controller.previewAspect
            anchors.centerIn: parent
            width: Math.max(1, Math.min(viewport.width, viewport.height * aspect))
            height: width / aspect
            visible: root.hasImage
            Accessible.role: Accessible.Graphic
            Accessible.name: qsTr("Image preview: %1").arg(root.controller.selectedName)
            Item {
                id: resultClip
                x: root.hasResult ? frame.width * split.value : 0
                width: frame.width - x
                height: frame.height
                clip: true
                Image {
                    id: resultImage
                    x: -resultClip.x
                    width: frame.width
                    height: frame.height
                    source: root.hasResult ? root.controller.resultUrl :
                                             root.controller.originalPreviewUrl
                    sourceSize: Qt.size(2048, 2048)
                    asynchronous: true
                    autoTransform: true
                    fillMode: Image.PreserveAspectFit
                }
            }
            Item {
                width: frame.width * split.value
                height: frame.height
                clip: true
                visible: root.hasResult
                Image {
                    width: frame.width
                    height: frame.height
                    source: root.controller.originalPreviewUrl
                    sourceSize: Qt.size(2048, 2048)
                    asynchronous: true
                    autoTransform: true
                    fillMode: Image.PreserveAspectFit
                }
            }
            Rectangle {
                visible: root.hasResult && resultImage.status === Image.Ready
                x: frame.width * split.value - 1
                width: 2
                height: frame.height
                color: root.palette.highlight
            }
            BusyIndicator {
                anchors.centerIn: parent
                running: root.hasImage && resultImage.status === Image.Loading
                visible: running
            }
            Label {
                anchors.centerIn: parent
                visible: resultImage.status === Image.Error
                text: qsTr("This image preview could not be loaded.")
                color: Tokens.negativeTextColor
            }
        }
    }
    RowLayout {
        Layout.fillWidth: true
        visible: root.hasResult
        Label {
            text: qsTr("Original")
            color: palette.placeholderText
            font: Tokens.smallFont
        }
        Slider {
            id: split
            Layout.fillWidth: true
            from: 0
            to: 1
            value: 0.5
            Accessible.name: qsTr("Original and enhanced comparison")
        }
        Label {
            objectName: "resultScaleLabel"
            text: qsTr("Result · %1×").arg(Number(root.controller.resultScale).toLocaleString(
                                               Qt.locale(), 'g', 3))
            color: root.palette.highlight
            font: Tokens.smallFont
        }
    }
}
