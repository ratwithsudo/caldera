import QtQuick

Item {
    id: root

    property string label: ""
    property string value: ""
    property string actionLabel: "SELECT"
    property bool focused: false
    property int cell: Config.gridSize
    property int gap: 1

    readonly property int restHeight: cell
    readonly property int focusHeight: 2 * cell + gap
    readonly property int sideInset: width >= 16 * cell ? cell + gap : Config.blockPadding

    implicitWidth: parent ? parent.width : 0
    implicitHeight: focused ? focusHeight : restHeight
    width: parent ? parent.width : implicitWidth
    height: parent ? parent.height : implicitHeight

    Text {
        id: restValue
        visible: !root.focused && root.value.length > 0
        anchors.right: parent.right
        anchors.rightMargin: root.sideInset
        anchors.verticalCenter: parent.verticalCenter
        width: Math.min(implicitWidth, parent.width / 2)
        text: root.value
        color: Config.colorInactive
        horizontalAlignment: Text.AlignRight
        elide: Text.ElideLeft
        font.family: Config.font
        font.pixelSize: Config.fontSize
    }

    Text {
        visible: !root.focused
        anchors.left: parent.left
        anchors.leftMargin: root.sideInset
        anchors.right: restValue.visible ? restValue.left : parent.right
        anchors.rightMargin: restValue.visible ? Config.margin : Config.padding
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

        Text {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: root.sideInset
            anchors.rightMargin: root.sideInset
            anchors.top: parent.top
            anchors.topMargin: Config.blockPadding
            text: root.label
            color: "black"
            elide: Text.ElideRight
            font.family: Config.font
            font.pixelSize: Config.fontSize
            font.capitalization: Font.AllUppercase
        }

        DualSenseKeymap {
            id: selectPrompt
            visible: root.value.length < 1
            anchors.left: parent.left
            anchors.leftMargin: root.sideInset
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Config.blockPadding
            input: "cross"
            label: root.actionLabel
            color: "black"
            cell: root.cell
            gap: root.gap
        }

        DualSenseKeymap {
            id: valuePrompt
            visible: root.value.length > 0
            anchors.right: parent.right
            anchors.rightMargin: root.sideInset
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Config.blockPadding
            input: "cross"
            label: root.actionLabel
            color: "black"
            cell: root.cell
            gap: root.gap
        }

        Text {
            visible: root.value.length > 0
            anchors.left: parent.left
            anchors.right: valuePrompt.left
            anchors.leftMargin: root.sideInset
            anchors.rightMargin: Config.margin
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Config.blockPadding
            text: root.value
            color: "black"
            elide: Text.ElideLeft
            font.family: Config.font
            font.pixelSize: Config.fontSize * 2
        }
    }
}
