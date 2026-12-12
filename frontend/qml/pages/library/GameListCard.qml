import QtQuick

Item {
    id: root

    property int count: 0
    property int focusedIndex: 0
    property int cell: Config.gridSize
    property int gap: 0

    readonly property int cardWidth: list.cardWidth
    readonly property int focusHeight: list.focusHeight
    readonly property int focusedOffset: list.focusedOffset
    readonly property int contentHeight: list.contentHeight

    VerticalGameList {
        id: list
        anchors.fill: parent
        count: root.count
        focusedIndex: root.focusedIndex
        cell: root.cell
        gap: root.gap
    }
}
