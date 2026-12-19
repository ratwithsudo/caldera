import QtQuick

Item {
    id: root
    readonly property int cell: Config.gridSize
    readonly property int gap: 1
    readonly property int slotsAcross: Math.max(2, Math.floor((width + gap) / (cell + gap)))
    readonly property int slotsDown: Math.max(2, Math.floor((height + gap) / (cell + gap)))
    readonly property int boardWidth: slotsAcross * cell + (slotsAcross - 1) * gap
    readonly property int boardHeight: slotsDown * cell + (slotsDown - 1) * gap

    function refit() {
        grid.resize(slotsAcross - 1, slotsDown - 1)
    }

    function cellOrigin(column, row) {
        var originX = (width - boardWidth) / 2
        var originY = (height - boardHeight) / 2
        return Qt.point(originX + (column + 1) * (cell + gap), originY + row * (cell + gap))
    }

    opacity: 0.25

    Component.onCompleted: refit()
    onSlotsAcrossChanged: refit()
    onSlotsDownChanged: refit()

    Item {
        width: root.boardWidth
        height: root.boardHeight
        anchors.centerIn: parent

        Repeater {
            model: root.slotsAcross - 1

            Rectangle {
                required property int index
                x: root.cell + index * (root.cell + root.gap)
                y: 0
                width: root.gap
                height: root.boardHeight
                color: "white"
            }
        }

        Repeater {
            model: root.slotsDown - 1

            Rectangle {
                required property int index
                x: 0
                y: root.cell + index * (root.cell + root.gap)
                width: root.boardWidth
                height: root.gap
                color: "white"
            }
        }
    }
}
