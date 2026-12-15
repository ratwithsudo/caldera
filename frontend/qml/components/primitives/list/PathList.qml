import QtQuick

Item {
    id: root

    property string label: ""
    property string value: ""
    property bool editing: false
    property int cell: Config.gridSize
    property int gap: 1

    signal editFinished(string text)
    signal dismissed()
    property bool ready: false

    function pressFace(face) {
        editor.pressFace(face)
    }

    function edit(action) {
        editor.edit(action)
    }

    function takeCircle() {
        editor.takeCircle()
    }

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
        anchors.topMargin: Config.blockPadding
        anchors.bottomMargin: Config.blockPadding

        FontMetrics {
            id: fieldMetrics
            font.family: Config.font
            font.pixelSize: Config.fontSize * 2
        }

        Column {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            spacing: Config.margin
            z: root.editing ? 1 : 0

            Text {
                x: Config.blockPadding
                width: parent.width - Config.blockPadding * 2
                text: root.label
                color: "black"
                elide: Text.ElideRight
                font.family: Config.font
                font.pixelSize: Config.fontSize
                font.capitalization: Font.AllUppercase
            }

            T9KeypadBelow {
                id: editor
                visible: root.editing
                width: parent.width
                textWidth: width
                textHeight: Math.max(1, Math.ceil(fieldMetrics.height))
                color: "black"
                background: "transparent"
                capitalization: Font.AllUppercase
                fontSize: Config.fontSize * 2
                cell: root.cell
                gap: root.gap
                listening: root.editing
                onVisibleChanged: {
                    if (visible) {
                        text = root.value
                        focusField()
                    }
                }
                onDismissed: root.dismissed()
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
            visible: !root.editing
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            spacing: Config.margin

            DualSenseKeymap {
                input: "square"
                label: "CHOOSE DIR"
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
