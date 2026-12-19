import QtQuick

Item {
    id: root

    property int highlighted: 5
    property bool hints: false
    property var keys: []
    property int cell: Config.gridSize
    property int gap: 1
    property int fontSize: Config.fontSize
    property bool inList: false

    readonly property color hintColor: inList ? Config.colorBackground : Config.colorPrimary

    readonly property int primeSize: 2 * (cell + gap)
    readonly property int inset: Config.padding
    readonly property int sideSpace: cell
    readonly property int gridWidth: 6 * cell + 5 * gap
    readonly property int padWidth: gridWidth + sideSpace * 2
    readonly property int padHeight: 7 * cell + 6 * gap + inset * 2

    visible: !controller.keyboard
    implicitWidth: padWidth
    implicitHeight: controller.keyboard ? 0 : padHeight
    width: implicitWidth
    height: implicitHeight

    Rectangle {
        anchors.fill: parent
        color: root.inList ? Config.colorActive : Config.colorSurface
    }

    Rectangle {
        visible: root.hints
        z: 2
        x: root.sideSpace
        y: root.inset
        width: root.gridWidth
        height: 6 * root.cell + 5 * root.gap
        color: root.inList ? Config.colorActive : Config.colorSurface
    }

    Grid {
        visible: root.hints
        z: 3
        x: root.sideSpace
        y: root.inset + root.cell
        width: root.gridWidth
        height: 5 * root.cell + 4 * root.gap
        columns: 2
        columnSpacing: root.gap
        rowSpacing: 4

        Repeater {
            model: [
                { input: "stick", label: "SELECT KEY" },
                { input: "dpad", label: "CURSOR" },
                { input: "cross", label: "TYPE" },
                { input: "down", label: "END" },
                { input: "triangle", label: "NUMBER" },
                { input: "l1", label: "SELECT" },
                { input: "circle", label: "CANCEL" },
                { input: "r1", label: "DELETE" },
                { input: "r2", label: "PASTE" }
            ]

            DualSenseKeymap {
                required property var modelData
                input: modelData.input
                label: modelData.label
                color: root.hintColor
                maxCells: 3
                wrap: true
                cell: root.cell
                gap: root.gap
            }
        }
    }

    Item {
        x: root.sideSpace
        y: root.inset + 6 * (root.cell + root.gap)
        width: root.gridWidth
        height: root.cell

        Item {
            width: 3 * root.cell + 2 * root.gap
            height: parent.height

            DualSenseKeymap {
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                input: "share"
                label: "HINTS"
                color: root.hintColor
                maxCells: 3
                cell: root.cell
                gap: root.gap
            }
        }

        Item {
            x: 3 * (root.cell + root.gap)
            width: 3 * root.cell + 2 * root.gap
            height: parent.height

            DualSenseKeymap {
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                input: "square"
                label: "CONFIRM"
                color: root.hintColor
                maxCells: 3
                cell: root.cell
                gap: root.gap
            }
        }
    }

    Repeater {
        model: root.keys

        T9KeyPrime {
            required property var modelData
            required property int index
            readonly property int column: index % 3
            readonly property int row: Math.floor(index / 3)

            visible: !root.hints
            x: root.sideSpace + column * root.primeSize
            y: root.inset + row * root.primeSize
            digit: modelData.digit
            letters: modelData.letters
            highlighted: Number(modelData.digit) === root.highlighted
            inList: root.inList
            cell: root.cell
            gap: root.gap
            fontSize: root.fontSize
        }
    }
}
