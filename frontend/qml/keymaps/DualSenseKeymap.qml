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
    readonly property int labelRoom: Math.max(0, width - iconSize - Config.padding - sidePad * 2)
    readonly property int naturalLabel: Math.ceil(labelMetrics.advanceWidth(label))
    readonly property int shownLabel: wrapping || (maxCells > 0 && fittedCells > maxCells)
                                      ? Math.min(naturalLabel, labelRoom)
                                      : naturalLabel
    readonly property int usedWidth: iconSize + Config.padding + shownLabel
    readonly property int contentX: center ? Math.max(0, Math.round((width - usedWidth) / 2)) : sidePad
    readonly property int contentWidth: iconSize + Config.padding + naturalLabel

    FontMetrics {
        id: labelMetrics
        font.family: Config.font
        font.pixelSize: root.labelSize
    }
    readonly property int fittedCells: Math.max(1, Math.ceil((contentWidth + gap) / (cell + gap)))
    readonly property int spanCells: wrapping ? maxCells : (maxCells > 0 ? Math.min(maxCells, fittedCells) : fittedCells)

    implicitWidth: cellBound
                   ? spanCells * cell + (spanCells - 1) * gap
                   : contentWidth + Config.cardEdge * 2
    implicitHeight: Math.max(iconSize, wrapping ? keyLabel.height : keyLabel.implicitHeight)
    width: implicitWidth
    height: implicitHeight

    function iconFor(name) {
        const file = {
            "cross": "T_P5_CrossAlt_2.png",
            "circle": "T_P5_CircleAlt_2.png",
            "square": "T_P5_SquareAlt_2.png",
            "triangle": "T_P5_TriangleAlt_2.png",
            "up": "T_P5_Dpad_UPAlt_2.png",
            "down": "T_P5_Dpad_DownAlt_2.png",
            "left": "T_P5_Dpad_LeftAlt_2.png",
            "right": "T_P5_Dpad_RightAlt_2.png",
            "dpad": "T_P5_DpadAlt_2.png",
            "l1": "T_P5_L1Alt_2.png",
            "r1": "T_P5_R1Alt_2.png",
            "l2": "T_P5_L2Alt_2.png",
            "r2": "T_P5_R2Alt_2.png",
            "options": "T_P5_OptionsAlt_2.png",
            "share": "T_P5_ShareAlt_2.png",
            "stick": "T_P5_L_2DAlt_2.png",
            "touchpad": "T_P5_Touch_PadAlt_2.png"
        }
        const found = file[name]
        return found ? "qrc:/images/keys/p5/" + found : ""
    }

    Image {
        id: keyIcon
        x: root.contentX
        y: root.wrapping ? (parent.height - height) / 2 : 0
        width: root.iconSize
        height: root.iconSize
        source: root.iconFor(root.input)
        fillMode: Image.PreserveAspectFit
        asynchronous: true
    }

    Text {
        id: keyLabel
        x: root.contentX + root.iconSize + Config.padding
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
