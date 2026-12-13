import QtQuick

Item {
    id: root

    property string label: ""
    property string value: ""
    property bool editing: false
    property int cell: Config.gridSize
    property int gap: 1

    signal editFinished(string text)
    property bool ready: false

    Component.onCompleted: ready = true
    onEditingChanged: {
        if (!ready || editing)
            return
        editFinished(editor.text)
    }

    readonly property int rowHeight: 3 * cell + 2 * gap

    implicitWidth: parent ? parent.width : 0
    implicitHeight: rowHeight
    height: rowHeight

    Item {
        anchors.fill: parent
        anchors.margins: Config.componentMargin

        Column {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            spacing: Config.margin

            Text {
                width: parent.width
                text: root.label
                color: "black"
                elide: Text.ElideRight
                font.family: Config.font
                font.pixelSize: Config.fontSize
                font.capitalization: Font.AllUppercase
            }

            TextInput {
                id: editor
                width: parent.width
                visible: root.editing
                text: root.value
                color: "black"
                clip: true
                font.family: Config.font
                font.pixelSize: Config.fontSize * 2
                font.capitalization: Font.AllUppercase
                onVisibleChanged: {
                    if (visible) {
                        text = root.value
                        forceActiveFocus()
                    }
                }
            }

            Text {
                width: parent.width
                visible: !root.editing
                text: root.value
                color: "black"
                elide: Text.ElideRight
                font.family: Config.font
                font.pixelSize: Config.fontSize * 2
                font.capitalization: Font.AllUppercase
            }
        }

        Row {
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            spacing: Config.margin

            DualSenseKeymap {
                input: "square"
                label: "CHOOSE FILE/DIR"
                color: "black"
                cell: root.cell
                gap: root.gap
            }
            DualSenseKeymap {
                input: "triangle"
                label: "PASTE"
                color: "black"
                cell: root.cell
                gap: root.gap
            }
            DualSenseKeymap {
                input: "cross"
                label: "EDIT"
                color: "black"
                cell: root.cell
                gap: root.gap
            }
        }
    }
}
