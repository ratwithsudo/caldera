pragma Singleton
import QtQuick

QtObject {
    readonly property int gridSize: appSettings.gridSize
    readonly property int gridFont: 10
    readonly property string font: "Geist Mono"
    // PromptFont by Shinmera (Yukari Hafner), https://shinmera.com/promptfont
    readonly property string promptFont: "PromptFont"
    readonly property int fontSize: appSettings.fontSize
    readonly property string version: BuildInfo.version + " - INDEV"
    readonly property bool devMode: true
    readonly property bool devGrid: appSettings.devGrid
    readonly property bool windows: Qt.platform.os === "windows"

    
    readonly property color colorBackground: "#090909"
    readonly property color colorSurface: "#0d0d0d"
    readonly property color colorInactive: "#636363"
    readonly property color colorActive: "#FFE54F"
    readonly property color colorPrimary: "#FFFFFF"
    
    readonly property int iconSize: 30
    readonly property int gap: 1
    readonly property int cardEdge: Math.round(gridSize / 3)
    readonly property int blockInset: 8
    readonly property int blockPadding: 8
    readonly property int padding: 3
    readonly property int margin: 10
    function keypadBlock(cell, gap) {
        return controller.keyboard ? 0 : 7 * cell + 6 * gap + padding * 2
    }

    readonly property int keypadWidth: 8 * gridSize + 5 * gap
    readonly property int listWidth: keypadWidth + gap
    readonly property int border: 4
    readonly property real blur: 1
    readonly property real cardBlur: 1
    readonly property int letterHold: 750
    readonly property int animationDuration: appSettings.animationDuration
    readonly property int animationDelay: appSettings.animationDelay
}
