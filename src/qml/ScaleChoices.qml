pragma Singleton

import QtQuick

// The size and tiling choices every settings layout offers, so the layouts never drift apart
QtObject {
    readonly property var percents: [25, 50, 75, 100, 150, 200, 300, 400]
    readonly property var presetNames: [
        qsTr("0.25× · 25%"),
        qsTr("0.5× · 50%"),
        qsTr("0.75× · 75%"),
        qsTr("1× · 100%"),
        qsTr("1.5× · 150%"),
        qsTr("2× · 200%"),
        qsTr("3× · 300%"),
        qsTr("4× · 400%")
    ]
    readonly property var tileSizes: [32, 64, 128, 256, 512]

    function presetIndex(scale: real): int {
        return percents.indexOf(Math.round(scale * 100))
    }

    function describe(scale: real): string {
        if (scale < 1)
            return qsTr("Downscale with high-quality resizing. No GPU required.")
        if (scale === 1)
            return qsTr("Keep original dimensions. No enhancement applied.")
        return qsTr("Enhance and resize to the selected size. 100% is the original size.")
    }
}
