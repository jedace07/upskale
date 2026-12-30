pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Upskale

// The selected image with its result and a before/after comparison slider
ColumnLayout {
    id: root

    required property AppController controller
    required property AppActions actions
    readonly property bool hasImage: controller.selectedIndex >= 0
    readonly property bool hasResult: controller.hasResult

    spacing: Kirigami.Units.largeSpacing
    implicitHeight: Kirigami.Units.gridUnit * 18

    Item {
        id: viewport

        Layout.fillWidth: true
        Layout.fillHeight: true

        Kirigami.PlaceholderMessage {
            anchors.centerIn: parent
            width: Math.min(parent.width, Kirigami.Units.gridUnit * 24)
            visible: !root.hasImage
            icon.name: "document-import"
            text: qsTr("No images added")
            explanation: qsTr("Drop images here or choose files to upscale. PNG, JPEG, WebP, TIFF and BMP are supported.")
            helpfulAction: root.actions.addImages
        }

        Item {
            id: frame

            readonly property real aspect: root.controller.previewAspect

            objectName: "comparisonFrame"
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
                    source:
                        root.hasResult
                            ? root.controller.resultUrl
                            : root.controller.originalPreviewUrl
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
                color: Kirigami.Theme.highlightColor
            }

            QQC2.BusyIndicator {
                anchors.centerIn: parent
                running: root.hasImage && resultImage.status === Image.Loading
                visible: running
            }

            QQC2.Label {
                anchors.centerIn: parent
                visible: resultImage.status === Image.Error
                text: qsTr("This image preview could not be loaded.")
                color: Kirigami.Theme.negativeTextColor
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        visible: root.hasResult

        QQC2.Label {
            text: qsTr("Original")
            color: Kirigami.Theme.disabledTextColor
            font: Kirigami.Theme.smallFont
        }

        QQC2.Slider {
            id: split

            Layout.fillWidth: true
            from: 0
            to: 1
            value: 0.5
            Accessible.name: qsTr("Original and enhanced comparison")
        }

        QQC2.Label {
            objectName: "resultScaleLabel"
            text:
                qsTr("Result · %1×")
                    .arg(
                        Number(root.controller.resultScale)
                            .toLocaleString(Qt.locale(), 'g', 3)
                    )
            color: Kirigami.Theme.highlightColor
            font: Kirigami.Theme.smallFont
        }
    }
}
