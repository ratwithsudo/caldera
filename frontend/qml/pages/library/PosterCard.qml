import QtQuick
import QtQuick.Effects

Item {
    id: root

    property int gameIndex: 0
    property bool adding: false
    property bool focused: false
    property real fade: 1
    property int posterTick: 0

    opacity: fade

    Connections {
        target: steam
        function onPosterChanged(game) {
            if (game === root.gameIndex)
                root.posterTick++
        }
    }

    Item {
        id: cardFace
        anchors.fill: parent
        anchors.margins: Config.padding
        visible: !root.adding
        layer.enabled: true

        Rectangle {
            anchors.fill: parent
            color: "black"
        }

        Image {
            anchors.fill: parent
            source: {
                root.posterTick
                return root.adding ? "" : steam.poster(root.gameIndex)
            }
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
        }
    }

    MultiEffect {
        x: cardFace.x
        y: cardFace.y
        width: cardFace.width
        height: cardFace.height
        visible: !root.adding
        source: cardFace
        autoPaddingEnabled: true
        shadowEnabled: true
        shadowBlur: Config.cardBlur
        shadowOpacity: 0.9
        shadowVerticalOffset: 14
        shadowColor: "black"
    }

    Item {
        anchors.centerIn: parent
        visible: root.adding
        width: crossIcon.width + Config.padding + addLabel.width
        height: Math.max(crossIcon.height, addLabel.height)

        Image {
            id: crossIcon
            anchors.verticalCenter: parent.verticalCenter
            width: Config.fontSize
            height: Config.fontSize
            source: "qrc:/images/cross.png"
            fillMode: Image.PreserveAspectFit
        }

        Text {
            id: addLabel
            anchors.verticalCenter: parent.verticalCenter
            anchors.left: crossIcon.right
            anchors.leftMargin: Config.padding
            text: "ADD GAME"
            color: "white"
            font.family: Config.font
            font.pixelSize: Config.fontSize
            font.bold: false
        }
    }

    Rectangle {
        visible: root.focused
        z: 1
        x: -Config.border
        y: -Config.border
        width: parent.width + Config.border * 2
        height: parent.height + Config.border * 2
        color: "transparent"
        border.width: Config.border
        border.color: Config.colorActive
    }
}
