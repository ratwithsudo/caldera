import QtQuick
import QtQuick.Effects

Item {
    id: root
    property int count: 0
    property int cell: Config.grid_size
    property int gap: 0
    property int focusedIndex: 0

    readonly property int entryCount: count + 1

    function moveFocus(delta) {
        if (entryCount < 1)
            return
        focusedIndex = (focusedIndex + (delta % entryCount) + entryCount) % entryCount
    }

    readonly property int columns: 4
    readonly property int rows: 5
    readonly property int cardWidth: columns * cell + (columns - 1) * gap
    readonly property int focusHeight: rows * cell + (rows - 1) * gap
    readonly property int restHeight: cell

    readonly property int focusedOffset: focusedIndex * (restHeight + gap)

    readonly property int contentHeight: {
        let height = 0
        for (let i = 0; i < entryCount; ++i) {
            height += (i === focusedIndex ? focusHeight : restHeight) + (i + 1 < entryCount ? gap : 0)
        }
        return height
    }

    implicitWidth: cardWidth
    implicitHeight: contentHeight
    width: implicitWidth
    height: implicitHeight

    Repeater {
        model: root.count

        Item {
            id: card
            required property int index
            property int posterTick: 0
            readonly property bool focused: index === root.focusedIndex

            Connections {
                target: steam
                function onPosterChanged(game) {
                    if (game === card.index)
                        card.posterTick++
                }
            }

            x: 0
            y: {
                const focus = root.focusedIndex
                let pos = 0
                for (let i = 0; i < index; ++i) {
                    pos += (i === focus ? root.focusHeight : root.restHeight) + root.gap
                }
                return pos
            }
            z: focused ? 1 : 0
            opacity: {
                const steps = Math.abs(index - root.focusedIndex)
                const maxSteps = root.entryCount - 1
                return maxSteps > 0 ? 1 - steps / maxSteps : 1
            }
            width: root.cardWidth
            height: focused ? root.focusHeight : root.restHeight

            Item {
                id: cardFace
                anchors.fill: parent
                anchors.margins: Config.padding
                visible: false
                layer.enabled: true

                Rectangle {
                    anchors.fill: parent
                    color: "black"
                }

                Image {
                    anchors.fill: parent
                    source: {
                        card.posterTick
                        return steam.poster(card.index)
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
                source: cardFace
                autoPaddingEnabled: true
                shadowEnabled: true
                shadowBlur: Config.card_blur
                shadowOpacity: 0.9
                shadowVerticalOffset: 14
                shadowColor: "black"
            }

            Rectangle {
                visible: parent.focused
                z: 1
                x: -Config.border
                y: -Config.border
                width: parent.width + Config.border * 2
                height: parent.height + Config.border * 2
                color: "transparent"
                border.width: Config.border
                border.color: Config.color_active
            }
        }
    }

    Item {
        readonly property int index: root.count
        readonly property bool focused: root.focusedIndex === index

        x: 0
        y: {
            const focus = root.focusedIndex
            let pos = 0
            for (let i = 0; i < index; ++i) {
                pos += (i === focus ? root.focusHeight : root.restHeight) + root.gap
            }
            return pos
        }
        z: focused ? 1 : 0
        opacity: {
            const steps = Math.abs(index - root.focusedIndex)
            const maxSteps = root.entryCount - 1
            return maxSteps > 0 ? 1 - steps / maxSteps : 1
        }
        width: root.cardWidth
        height: focused ? root.focusHeight : root.restHeight

        Item {
            anchors.centerIn: parent
            width: crossIcon.width + Config.padding + addLabel.width
            height: Math.max(crossIcon.height, addLabel.height)

            Image {
                id: crossIcon
                anchors.verticalCenter: parent.verticalCenter
                width: Config.fontsize
                height: Config.fontsize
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
                font.pixelSize: Config.fontsize
                font.bold: false
            }
        }

        Rectangle {
            visible: parent.focused
            z: 1
            x: -Config.border
            y: -Config.border
            width: parent.width + Config.border * 2
            height: parent.height + Config.border * 2
            color: "transparent"
            border.width: Config.border
            border.color: Config.color_active
        }
    }
}
