import QtQuick

Item {
    id: root
    property int count: 10
    property int columns: 3
    property int rows: 4
    property int cell: Config.grid_size
    property int gap: 0
    property int focusedIndex: 0

    function moveFocus(delta) {
        const next = Math.max(0, Math.min(count - 1, focusedIndex + delta))
        focusedIndex = next
    }

    readonly property int blockWidth: columns * cell + (columns - 1) * gap
    readonly property int blockHeight: rows * cell + (rows - 1) * gap
    readonly property int stride: columns * (cell + gap)

    implicitWidth: (count - 1) * stride + blockWidth
    implicitHeight: blockHeight
    width: implicitWidth
    height: implicitHeight

    Repeater {
        model: root.count

        Item {
            required property int index
            readonly property bool focused: index === root.focusedIndex

            x: index * root.stride
            y: 0
            width: root.blockWidth
            height: root.blockHeight

            Rectangle {
                visible: parent.focused
                x: -Config.border
                y: -Config.border
                width: parent.width + Config.border * 2
                height: parent.height + Config.border * 2
                color: "transparent"
                border.width: Config.border
                border.color: Config.color_active
            }

            Rectangle {
                anchors.fill: parent
                anchors.margins: Config.padding
                color: "black"
            }
        }
    }
}
