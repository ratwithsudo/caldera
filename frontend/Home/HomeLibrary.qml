import QtQuick

Window {
    id: root
    width: 1100
    height: 720
    visible: true
    title: "Caldera"
    color: "#f7f7f7"

    DevGrid {
        id: devGrid
        anchors.fill: parent
        anchors.margins: Config.margin
        visible: Config.dev_grid
        z: 0
    }

    LibraryRow {
        id: library
        z: 1
        x: devGrid.x + devGrid.cellOrigin(0, 14).x
        y: devGrid.y + devGrid.cellOrigin(0, 14).y
        cell: devGrid.cell
        gap: devGrid.gap
    }

    Connections {
        target: controller
        function onLeft() {
            library.moveFocus(-1)
        }
        function onRight() {
            library.moveFocus(1)
        }
    }
}
