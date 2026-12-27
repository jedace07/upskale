import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

QQC2.ItemDelegate {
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
    width: Kirigami.Units.gridUnit * 7.5
    padding: Kirigami.Units.smallSpacing * 2
    hoverEnabled: true
    focusPolicy: Qt.NoFocus
    Accessible.name: qsTr("%1 · %2").arg(model.fileName).arg(labels[model.state] || model.state)
    QQC2.ToolTip.text: model.errorText || model.fileName
    QQC2.ToolTip.visible: hovered
    onClicked: chosen(index)
    contentItem: ColumnLayout {
        spacing: Kirigami.Units.smallSpacing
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
        QQC2.Label {
            Layout.fillWidth: true
            text: root.model.fileName
            elide: Text.ElideMiddle
            color: root.highlighted ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.textColor
            font: Kirigami.Theme.smallFont
        }
        QQC2.Label {
            Layout.fillWidth: true
            text: thumbnail.status === Image.Error ? qsTr("No preview") :
                                                     root.labels[root.model.state]
                                                     || root.model.state
            // Status colors would be unreadable on the selection, so it uses its own text color
            color: {
                if (root.highlighted)
                    return Kirigami.Theme.highlightedTextColor;
                if (root.model.state === "Failed")
                    return Kirigami.Theme.negativeTextColor;
                if (root.model.state === "Done")
                    return Kirigami.Theme.positiveTextColor;
                return Kirigami.Theme.disabledTextColor;
            }
            font: Kirigami.Theme.smallFont
        }
    }
}
