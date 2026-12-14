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

    readonly property int contentWidth: iconSize + Config.padding + keyLabel.implicitWidth
    readonly property int spanCells: Math.max(1, Math.ceil((contentWidth + gap) / (cell + gap)))

    implicitWidth: spanCells * cell + (spanCells - 1) * gap
    implicitHeight: Math.max(iconSize, keyLabel.implicitHeight)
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
        width: root.iconSize
        height: root.iconSize
        source: root.iconFor(root.input)
        fillMode: Image.PreserveAspectFit
        asynchronous: true
    }

    Text {
        id: keyLabel
        anchors.left: keyIcon.right
        anchors.leftMargin: Config.padding
        anchors.verticalCenter: keyIcon.verticalCenter
        text: root.label
        color: root.color
        font.family: Config.font
        font.pixelSize: root.labelSize
        font.bold: false
    }
}
