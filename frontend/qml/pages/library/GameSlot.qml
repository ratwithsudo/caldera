import QtQuick

LibraryCard {
    id: root

    required property int index
    required property var browse
    required property bool showing

    edge: "left"
    revealed: showing
    homeX: browse.listX
    homeY: browse.cardY(index)
    width: browse.cardWidth
    height: browse.cardHeight(index)
    zOrder: index === browse.focusedIndex ? 2 : 1

    PosterCard {
        anchors.fill: parent
        gameIndex: root.index
        adding: root.index === root.browse.count
        focused: root.index === root.browse.focusedIndex
        fade: root.browse.cardOpacity(root.index)
    }
}
