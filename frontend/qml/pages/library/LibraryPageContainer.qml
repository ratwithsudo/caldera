import QtQuick
import QtQuick.Effects

Item {
    id: root
    required property var board

    readonly property int focusedIndex: library.focusedIndex
    readonly property int libraryRow: Math.max(1, board.slotsDown - library.rows - 1)
    readonly property int detailColumns: 15
    readonly property int detailMaxWidth: detailColumns * board.cell + (detailColumns - 1) * board.gap

    Item {
        id: logoFrame
        x: library.x
        width: root.detailMaxWidth
        height: gameLogo.y + gameLogo.height + Config.padding
        y: board.y + board.cellOrigin(0, Math.max(0, root.libraryRow - 2)).y + board.cell - height

        Image {
            id: gameLogo
            x: Config.padding
            y: Config.padding
            width: parent.width - Config.padding * 2
            height: {
                var minHeight = board.cell
                var maxHeight = 6 * board.cell + 5 * board.gap
                if (sourceSize.width <= 0 || sourceSize.height <= 0)
                    return minHeight
                var natural = width * sourceSize.height / sourceSize.width
                return Math.round(Math.max(minHeight, Math.min(maxHeight, natural)))
            }
            visible: false
            layer.enabled: true
            source: steam.logo(library.focusedIndex)
            fillMode: Image.PreserveAspectFit
            horizontalAlignment: Image.AlignHCenter
            verticalAlignment: Image.AlignVCenter
            asynchronous: true
        }

        MultiEffect {
            x: gameLogo.x
            y: gameLogo.y
            width: gameLogo.width
            height: gameLogo.height
            source: gameLogo
            autoPaddingEnabled: true
            shadowEnabled: true
            shadowBlur: Config.blur
            shadowOpacity: 0.85
            shadowVerticalOffset: 14
            shadowColor: "black"
        }
    }

    LibraryRow {
        id: library
        x: board.x + board.cellOrigin(0, 0).x
        y: board.y + board.cellOrigin(0, root.libraryRow).y
        count: steam.count
        cell: board.cell
        gap: board.gap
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
