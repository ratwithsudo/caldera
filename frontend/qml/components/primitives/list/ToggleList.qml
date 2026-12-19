import QtQuick

Item {
    id: root

    property string label: ""
    property bool value: false
    property bool focused: false
    property int cell: Config.gridSize
    property int gap: 1

    readonly property int restHeight: cell
    readonly property int focusHeight: 2 * cell + gap
    readonly property int sideInset: width >= 16 * cell ? cell + gap : Config.blockPadding
    readonly property string stateText: value ? "ON" : "OFF"

    implicitWidth: parent ? parent.width : 0
    implicitHeight: focused ? focusHeight : restHeight
    width: parent ? parent.width : implicitWidth
    height: parent ? parent.height : implicitHeight

    Text {
        id: restState
        visible: !root.focused
        anchors.right: parent.right
        anchors.rightMargin: root.sideInset
        anchors.verticalCenter: parent.verticalCenter
        text: root.stateText
        color: Config.colorInactive
        font.family: Config.font
        font.pixelSize: Config.fontSize
        font.capitalization: Font.AllUppercase
    }

    Text {
        visible: !root.focused
        anchors.left: parent.left
        anchors.leftMargin: root.sideInset
        anchors.right: restState.left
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

        Text {
            id: state
            anchors.left: parent.left
            anchors.leftMargin: root.sideInset
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Config.blockPadding
            text: root.stateText
            color: "black"
            font.family: Config.font
            font.pixelSize: Config.fontSize * 2
            font.bold: true
            font.capitalization: Font.AllUppercase
        }

        DualSenseKeymap {
            anchors.right: parent.right
            anchors.rightMargin: root.sideInset
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Config.blockPadding
            input: "cross"
            label: "TOGGLE"
            color: "black"
            cell: root.cell
            gap: root.gap
        }
    }
}
