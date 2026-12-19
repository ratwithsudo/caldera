import QtQuick

Item {
    id: root

    property string input: "cross"
    property string label: ""
    property color color: "white"
    property int labelSize: Config.fontSize
    property int iconSize: Math.round(labelSize * Config.iconSize / Config.fontSize)
    property int cell: Config.gridSize
    property int gap: 1
    property int maxCells: 0
    property bool wrap: false
    property bool center: false

    readonly property bool wrapping: wrap && maxCells > 0
    readonly property bool cellBound: wrapping || maxCells > 0
    readonly property int sidePad: cellBound ? 0 : Config.cardEdge
    readonly property bool hasGlyph: glyph.length > 0
    readonly property int iconSpan: hasGlyph ? iconSize : 0
    readonly property int iconGap: hasGlyph && label.length > 0 ? Config.padding : 0
    readonly property int labelRoom: Math.max(0, width - iconSpan - iconGap - sidePad * 2)
    readonly property int naturalLabel: Math.ceil(labelMetrics.advanceWidth(label))
    readonly property int shownLabel: wrapping || (maxCells > 0 && fittedCells > maxCells)
                                      ? Math.min(naturalLabel, labelRoom)
                                      : naturalLabel
    readonly property int usedWidth: iconSpan + iconGap + shownLabel
    readonly property int contentX: center ? Math.max(0, Math.round((width - usedWidth) / 2)) : sidePad
    readonly property int contentWidth: iconSpan + iconGap + naturalLabel

    FontMetrics {
        id: labelMetrics
        font.family: Config.font
        font.pixelSize: root.labelSize
    }
    readonly property int fittedCells: Math.max(1, Math.ceil((contentWidth + gap) / (cell + gap)))
    readonly property int spanCells: wrapping ? maxCells : (maxCells > 0 ? Math.min(maxCells, fittedCells) : fittedCells)

    implicitWidth: !hasGlyph && label.length === 0
                   ? 0
                   : cellBound
                     ? spanCells * cell + (spanCells - 1) * gap
                     : contentWidth + Config.cardEdge * 2
    implicitHeight: Math.max(hasGlyph ? iconSize : 0, label.length > 0 ? (wrapping ? keyLabel.height : keyLabel.implicitHeight) : 0)
    width: implicitWidth
    height: implicitHeight

    readonly property string glyph: PromptGlyphs.glyph(PromptGlyphs.pad, input)

    Item {
        id: keyIcon
        x: root.contentX
        y: root.wrapping ? (parent.height - height) / 2 : 0
        visible: root.hasGlyph
        width: root.iconSpan
        height: root.hasGlyph ? root.iconSize : 0

        Text {
            anchors.fill: parent
            text: root.glyph
            color: root.color
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            renderType: Text.CurveRendering
            font: controller.iconFont(root.iconSize)
        }
    }

    Text {
        id: keyLabel
        x: root.contentX + root.iconSpan + root.iconGap
        anchors.verticalCenter: keyIcon.verticalCenter
        text: root.label
        color: root.color
        font.family: Config.font
        font.pixelSize: root.labelSize
        font.bold: false
        wrapMode: root.wrapping ? Text.WordWrap : Text.NoWrap
        horizontalAlignment: root.center && root.wrapping ? Text.AlignHCenter : Text.AlignLeft
        maximumLineCount: root.wrapping ? 2 : 1
        elide: root.wrapping || (root.maxCells > 0 && root.fittedCells > root.maxCells) ? Text.ElideRight : Text.ElideNone
        width: root.wrapping || (root.maxCells > 0 && root.fittedCells > root.maxCells)
               ? root.shownLabel
               : implicitWidth
    }
}
