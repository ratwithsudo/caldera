import QtQuick

Item {
    id: root

    property string label: ""
    property string value: ""
    property var options: []
    property bool focused: true
    property bool open: false
    property int highlight: 0
    property int cell: Config.gridSize
    property int gap: 1
    property int windowSize: 5

    readonly property int optionCount: options ? options.length : 0
    readonly property int shown: Math.min(windowSize, optionCount)
    readonly property int restHeight: cell
    readonly property int focusHeight: 2 * cell + gap
    readonly property int sideInset: width >= 16 * cell ? cell + gap : Config.blockPadding
    readonly property int windowStart: {
        if (optionCount <= windowSize)
            return 0
        var start = highlight - Math.floor((windowSize - 1) / 2)
        if (start < 0)
            return 0
        var last = optionCount - windowSize
        return start > last ? last : start
    }

    implicitWidth: parent ? parent.width : 0
    implicitHeight: !focused ? restHeight : (open && shown > 0 ? focusHeight + gap + shown * cell + (shown - 1) * gap : focusHeight)
    width: parent ? parent.width : implicitWidth
    height: parent ? parent.height : implicitHeight
    clip: true

    Text {
        id: restValue
        visible: !root.focused && root.value.length > 0
        anchors.right: parent.right
        anchors.rightMargin: root.sideInset
        anchors.verticalCenter: parent.verticalCenter
        width: Math.min(implicitWidth, parent.width / 2)
        text: root.value
        color: Config.colorInactive
        horizontalAlignment: Text.AlignRight
        elide: Text.ElideRight
        font.family: Config.font
        font.pixelSize: Config.fontSize
        font.capitalization: Font.AllUppercase
    }

    Text {
        visible: !root.focused
        anchors.left: parent.left
        anchors.leftMargin: root.sideInset
        anchors.right: restValue.visible ? restValue.left : parent.right
        anchors.rightMargin: restValue.visible ? Config.margin : Config.padding
        anchors.verticalCenter: parent.verticalCenter
        text: root.label
        color: "white"
        elide: Text.ElideRight
        font.family: Config.font
        font.pixelSize: Config.fontSize
        font.capitalization: Font.AllUppercase
    }

    Item {
        id: header
        visible: root.focused
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: root.focusHeight

        Text {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: root.sideInset
            anchors.rightMargin: root.sideInset
            anchors.top: parent.top
            anchors.topMargin: Config.blockPadding
            text: root.label
            color: "black"
            elide: Text.ElideRight
            font.family: Config.font
            font.pixelSize: Config.fontSize
            font.capitalization: Font.AllUppercase
        }

        Text {
            anchors.left: parent.left
            anchors.right: changePrompt.left
            anchors.leftMargin: root.sideInset
            anchors.rightMargin: Config.margin
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Config.blockPadding
            text: root.value
            color: "black"
            elide: Text.ElideRight
            font.family: Config.font
            font.pixelSize: Config.fontSize * 2
            font.capitalization: Font.AllUppercase
        }

        DualSenseKeymap {
            id: changePrompt
            anchors.right: parent.right
            anchors.rightMargin: root.sideInset
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Config.blockPadding
            input: "cross"
            label: root.open ? "SELECT" : "CHANGE"
            color: "black"
            cell: root.cell
            gap: root.gap
        }
    }

    Rectangle {
        visible: root.focused && root.open && root.shown > 0
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: header.bottom
        anchors.bottom: parent.bottom
        color: Config.colorSurface

        Repeater {
            model: root.shown

            Item {
                required property int index

                readonly property int optionIndex: root.windowStart + index
                readonly property bool chosen: optionIndex === root.highlight

                width: parent.width
                height: root.cell
                y: root.gap + index * (root.cell + root.gap)

                Rectangle {
                    anchors.fill: parent
                    visible: parent.chosen
                    color: Config.colorActive
                }

                Text {
                    anchors.fill: parent
                    anchors.leftMargin: root.sideInset
                    anchors.rightMargin: root.sideInset
                    text: root.options[parent.optionIndex]
                    color: parent.chosen ? "black" : "white"
                    verticalAlignment: Text.AlignVCenter
                    elide: Text.ElideRight
                    font.family: Config.font
                    font.pixelSize: Config.fontSize
                    font.capitalization: Font.AllUppercase
                }
            }
        }
    }
}
