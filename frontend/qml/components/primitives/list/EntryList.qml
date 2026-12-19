import QtQuick

Item {
    id: root

    property string label: ""
    property string value: ""
    property bool focused: false
    property bool editing: false
    property bool secret: false
    readonly property string shownValue: secret && value.length > 0 ? "••••••••" : value
    property int cell: Config.gridSize
    property int gap: 1
    property int capitalization: Font.MixedCase
    property var prompts: [
        { input: "square", label: "CHOOSE DIRECTORY" },
        { input: "triangle", label: "PASTE" },
        { input: "cross", label: "OPEN KEYPAD" }
    ]

    signal editFinished(string text)
    signal dismissed()

    property bool ready: false

    readonly property int restHeight: cell
    readonly property int focusHeight: 2 * cell + gap
    readonly property int sideInset: width >= 16 * cell ? cell + gap : Config.blockPadding
    readonly property bool compactPrompts: width < 16 * cell
    readonly property int padHeight: Config.keypadBlock(cell, gap)
    readonly property var shownPrompts: {
        if (!controller.keyboard)
            return prompts
        const kept = []
        for (let i = 0; i < prompts.length; ++i) {
            if (prompts[i].label !== "OPEN KEYPAD")
                kept.push(prompts[i])
        }
        return kept
    }
    readonly property int editHeight: focusHeight + cell + padHeight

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

    implicitWidth: parent ? parent.width : 0
    implicitHeight: editing ? editHeight : (focused ? focusHeight : restHeight)
    width: parent ? parent.width : implicitWidth
    height: parent ? parent.height : implicitHeight

    Text {
        id: restValue
        visible: !root.focused && root.value.length > 0
        anchors.right: parent.right
        anchors.rightMargin: root.sideInset
        anchors.verticalCenter: parent.verticalCenter
        width: Math.min(implicitWidth, parent.width / 2)
        text: root.shownValue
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

        FontMetrics {
            id: fieldMetrics
            font.family: Config.font
            font.pixelSize: Config.fontSize * 2
        }

        Text {
            id: title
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

        T9KeypadBelow {
            id: editor
            visible: root.editing
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: root.sideInset
            anchors.rightMargin: root.sideInset
            anchors.top: title.bottom
            anchors.topMargin: Config.margin
            textWidth: width
            textHeight: Math.max(1, Math.ceil(fieldMetrics.height))
            color: "black"
            background: "transparent"
            capitalization: root.capitalization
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
            id: valueText
            visible: !root.editing
            anchors.left: parent.left
            anchors.right: prompts.left
            anchors.leftMargin: root.sideInset
            anchors.rightMargin: Config.margin
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Config.blockPadding
            text: root.shownValue
            color: "black"
            elide: Text.ElideLeft
            font.family: Config.font
            font.pixelSize: Config.fontSize * 2
        }

        Row {
            id: prompts
            visible: !root.editing
            anchors.right: parent.right
            anchors.rightMargin: root.sideInset
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Config.blockPadding
            spacing: Config.margin

            Repeater {
                model: root.shownPrompts

                DualSenseKeymap {
                    required property var modelData
                    input: modelData.input
                    label: root.compactPrompts ? "" : modelData.label
                    color: "black"
                    cell: root.cell
                    gap: root.gap
                }
            }
        }
    }
}
