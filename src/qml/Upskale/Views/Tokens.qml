pragma Singleton
import QtQuick

// Sizes and colors the shared views take from the shell, named after Kirigami's
// Units and Theme so the Kirigami shell can bind each one to its counterpart
QtObject {
    id: root
    readonly property FontMetrics metrics: FontMetrics {}
    readonly property SystemPalette system: SystemPalette {}
    readonly property bool dark: Application.styleHints.colorScheme === Qt.ColorScheme.Dark || (
                                     Application.styleHints.colorScheme === Qt.ColorScheme.Unknown
                                     && system.window.hslLightness < 0.5)
    property real gridUnit: Math.round(metrics.height / 2) * 2
    property real smallSpacing: 4
    property real mediumSpacing: 6
    property real largeSpacing: 8
    property color positiveTextColor: dark ? "#9cd5bb" : "#246c4d"
    property color negativeTextColor: dark ? "#ffb4b4" : "#ac263d"
    property font smallFont: Qt.font({
                                         "family": Application.font.family,
                                         "pointSize": Application.font.pointSize * 0.85
                                     })
}
