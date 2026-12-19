import QtQuick

Window {
    id: root
    width: 1100
    height: 720
    visible: true
    title: "Caldera"
    color: "#ffffff"

    DevGrid {
        anchors.fill: parent
        visible: Config.devMode
        enabled: false
        z: 100
    }
}
