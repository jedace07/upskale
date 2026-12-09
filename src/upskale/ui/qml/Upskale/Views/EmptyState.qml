import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: root
    required property AppActions actions
    spacing: Tokens.largeSpacing
    Button {
        Layout.alignment: Qt.AlignHCenter
        icon.name: "document-import"
        icon.width: Tokens.gridUnit * 3
        icon.height: Tokens.gridUnit * 3
        display: AbstractButton.IconOnly
        flat: true
        focusPolicy: Qt.NoFocus
        Accessible.ignored: true
        onClicked: root.actions.addImages.trigger()
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("No images added")
        font.pointSize: Application.font.pointSize * 1.6
        font.weight: Font.Medium
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        Accessible.role: Accessible.Heading
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("Drop images here or choose files to upscale.")
        color: palette.placeholderText
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
    }
    Button {
        Layout.alignment: Qt.AlignHCenter
        Layout.topMargin: Tokens.largeSpacing
        text: qsTr("Choose images")
        highlighted: true
        enabled: root.actions.addImages.enabled
        onClicked: root.actions.addImages.trigger()
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("PNG, JPEG, WebP, TIFF and BMP")
        color: palette.placeholderText
        font: Tokens.smallFont
        horizontalAlignment: Text.AlignHCenter
    }
}
