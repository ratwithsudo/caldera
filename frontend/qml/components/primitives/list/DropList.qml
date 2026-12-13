import QtQuick

Item {
    id: root

    property string label: ""
    property string value: ""
    property var options: []
    property bool open: false
    property int highlight: 0
    property int cell: Config.gridSize
    property int gap: 1
    property int windowSize: 5

    readonly property int optionCount: options ? options.length : 0
    readonly property int shown: Math.min(windowSize, optionCount)
    readonly property int rowHeight: 3 * cell + 2 * gap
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
    implicitHeight: rowHeight
    height: rowHeight
    clip: true

    Item {
        id: header
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: root.rowHeight

        Item {
            anchors.fill: parent
            anchors.margins: Config.componentMargin

            Column {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                spacing: Config.margin

                Text {
                    width: parent.width
                    text: root.label
                    color: "black"
                    elide: Text.ElideRight
                    font.family: Config.font
                    font.pixelSize: Config.fontSize
                    font.capitalization: Font.AllUppercase
                }

                Text {
                    width: parent.width
                    text: root.value
                    color: "black"
                    elide: Text.ElideRight
                    font.family: Config.font
                    font.pixelSize: Config.fontSize * 2
                    font.capitalization: Font.AllUppercase
                }
            }

            Row {
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                spacing: Config.margin

                DualSenseKeymap {
                    input: "cross"
                    label: root.open ? "SELECT" : "CHANGE"
                    color: "black"
                    cell: root.cell
                    gap: root.gap
                }
            }
        }
    }

    Rectangle {
        visible: root.open && root.shown > 0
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
                    anchors.leftMargin: Config.componentMargin
                    anchors.rightMargin: Config.componentMargin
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
