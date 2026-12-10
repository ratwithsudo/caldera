import QtQuick
import QtQuick.Effects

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
    readonly property int restWidth: cell
    readonly property int restHeight: 3 * cell + 2 * gap

    readonly property int contentWidth: {
        let width = 0
        for (let i = 0; i < count; ++i) {
            width += (i === focusedIndex ? blockWidth : restWidth) + (i + 1 < count ? gap : 0)
        }
        return width
    }

    implicitWidth: contentWidth
    implicitHeight: blockHeight
    width: implicitWidth
    height: implicitHeight

    Repeater {
        model: root.count

        Item {
            required property int index
            readonly property bool focused: index === root.focusedIndex

            x: {
                const focus = root.focusedIndex
                let pos = 0
                for (let i = 0; i < index; ++i) {
                    pos += (i === focus ? root.blockWidth : root.restWidth) + root.gap
                }
                return pos
            }
            y: root.height - height
            z: focused ? 1 : 0
            width: focused ? root.blockWidth : root.restWidth
            height: focused ? root.blockHeight : root.restHeight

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
                    source: steam.poster(index)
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
}
