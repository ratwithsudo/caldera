import QtQuick

Item {
    id: root

    property int count: 0
    property int currentIndex: 0
    property int cell: Config.gridSize
    property int gap: 1
    property int focusHeight: 4 * cell + 3 * gap
    property Component delegate

    readonly property int pitch: cell + gap

    function rowY(index) {
        var focus = currentIndex
        var normalBefore = index - (focus < index ? 1 : 0)
        var focusedBefore = focus < index ? 1 : 0
        return normalBefore * pitch + focusedBefore * (focusHeight + gap)
    }

    implicitHeight: count < 1 ? 0 : rowY(count - 1) + (currentIndex === count - 1 ? focusHeight : cell)
    implicitWidth: parent ? parent.width : 0

    Repeater {
        model: root.count

        Item {
            id: row
            required property int index

            width: root.width
            y: root.rowY(index)
            z: index === root.currentIndex ? 1 : 0
            height: index === root.currentIndex ? root.focusHeight : root.cell

            Rectangle {
                anchors.fill: parent
                color: row.index === root.currentIndex ? Config.colorActive : "transparent"
            }

            Loader {
                id: body
                anchors.fill: parent
                sourceComponent: root.delegate

                Binding {
                    target: body.item
                    property: "index"
                    value: row.index
                    when: body.item !== null
                }
                Binding {
                    target: body.item
                    property: "focused"
                    value: row.index === root.currentIndex
                    when: body.item !== null
                }
            }
        }
    }
}
