import QtQuick

Window {
    id: root
    width: 1100
    height: 720
    visible: true
    title: "Caldera"
    color: "black"

    BackgroundImage {
        anchors.fill: parent
        z: -2
        focusedIndex: libraryPageContainer.focusedIndex
    }

    DevGrid {
        id: devGrid
        anchors.fill: parent
        anchors.margins: Config.margin
        visible: Config.dev_grid
        z: 0
    }

    LibraryPageContainer {
        id: libraryPageContainer
        anchors.fill: parent
        z: 1
        board: devGrid
    }
}
