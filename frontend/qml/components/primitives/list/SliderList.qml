import QtQuick

Item {
    id: root

    property string label: ""
    property int value: 50
    property int from: 10
    property int to: 500
    property int step: 1
    property bool focused: false
    property int cell: Config.gridSize
    property int gap: 1

    readonly property int restHeight: cell
    readonly property int focusHeight: 2 * cell + gap
    readonly property int sideInset: width >= 16 * cell ? cell + gap : Config.blockPadding
    readonly property int barHeight: Math.round(cell * 2 / 3)
    readonly property int span: Math.max(1, to - from)
    readonly property real ratio: Math.max(0, Math.min(1, (value - from) / span))
    readonly property string valueText: String(value)

    implicitWidth: parent ? parent.width : 0
    implicitHeight: focused ? focusHeight : restHeight
    width: parent ? parent.width : implicitWidth
    height: parent ? parent.height : implicitHeight

    function clamp(next) {
        var stepped = from + Math.round((next - from) / step) * step
        if (stepped < from)
            return from
        if (stepped > to)
            return to
        return stepped
    }

    function nudge(delta) {
        return clamp(value + delta * step)
    }

    Text {
        id: restValue
        visible: !root.focused
        anchors.right: parent.right
        anchors.rightMargin: root.sideInset
        anchors.verticalCenter: parent.verticalCenter
        text: root.valueText
        color: Config.colorInactive
        font.family: Config.font
        font.pixelSize: Config.fontSize
    }

    Text {
        visible: !root.focused
        anchors.left: parent.left
        anchors.leftMargin: root.sideInset
        anchors.right: restValue.left
        anchors.rightMargin: Config.margin
        anchors.verticalCenter: parent.verticalCenter
        text: root.label
        color: "white"
        elide: Text.ElideRight
        font.family: Config.font
        font.pixelSize: Config.fontSize
        font.capitalization: Font.AllUppercase
    }

    Item {
        visible: root.focused
        anchors.fill: parent

        Item {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: root.cell

            Text {
                anchors.left: parent.left
                anchors.leftMargin: root.sideInset
                anchors.right: focusValue.left
                anchors.rightMargin: Config.margin
                anchors.verticalCenter: parent.verticalCenter
                text: root.label
                color: "black"
                elide: Text.ElideRight
                font.family: Config.font
                font.pixelSize: Config.fontSize
                font.capitalization: Font.AllUppercase
            }

            Text {
                id: focusValue
                anchors.right: parent.right
                anchors.rightMargin: root.sideInset
                anchors.verticalCenter: parent.verticalCenter
                text: root.valueText
                color: "black"
                font.family: Config.font
                font.pixelSize: Config.fontSize * 2
                font.bold: true
            }
        }

        Rectangle {
            id: track
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: root.sideInset
            anchors.rightMargin: root.sideInset
            y: root.cell + root.gap + Math.round((root.cell - root.barHeight) / 2)
            height: root.barHeight
            color: Qt.rgba(1, 1, 1, 0.35)

            Rectangle {
                width: parent.width * root.ratio
                height: parent.height
                color: "white"
            }
        }
    }
}
