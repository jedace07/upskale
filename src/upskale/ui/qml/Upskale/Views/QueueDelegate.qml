import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ItemDelegate {
    id: root
    required property int index
    required property var model
    signal chosen(int row)
    readonly property var labels: ({
                                       "Ready": qsTr("Ready"),
                                       "Queued": qsTr("Queued"),
                                       "Processing": qsTr("Processing"),
                                       "Done": qsTr("Done"),
                                       "Failed": qsTr("Failed"),
                                       "Cancelled": qsTr("Cancelled"),
                                       "Not completed": qsTr("Not completed")
                                   })
    width: Tokens.gridUnit * 7.5
    padding: Tokens.smallSpacing * 2
    hoverEnabled: true
    focusPolicy: Qt.NoFocus
    Accessible.name: qsTr("%1 · %2").arg(model.fileName).arg(labels[model.state] || model.state)
    ToolTip.text: model.errorText || model.fileName
    ToolTip.visible: hovered
    onClicked: chosen(index)
    contentItem: ColumnLayout {
        spacing: Tokens.smallSpacing
        Image {
            id: thumbnail
            Layout.fillWidth: true
            Layout.fillHeight: true
            source: root.model.previewUrl
            sourceSize: Qt.size(144, 64)
            fillMode: Image.PreserveAspectFit
            autoTransform: true
            asynchronous: true
            Accessible.ignored: true
        }
        Label {
            Layout.fillWidth: true
            text: root.model.fileName
            elide: Text.ElideMiddle
            color: root.highlighted ? root.palette.highlightedText : root.palette.text
            font: Tokens.smallFont
        }
        Label {
            Layout.fillWidth: true
            text: thumbnail.status === Image.Error ? qsTr("No preview") :
                                                     root.labels[root.model.state]
                                                     || root.model.state
            // Status colors would be unreadable on the selection, so it uses its own text color
            color: {
                if (root.highlighted)
                    return root.palette.highlightedText;
                if (root.model.state === "Failed")
                    return Tokens.negativeTextColor;
                if (root.model.state === "Done")
                    return Tokens.positiveTextColor;
                return root.palette.placeholderText;
            }
            font: Tokens.smallFont
        }
    }
}
