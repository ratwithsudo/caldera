import QtQuick

Item {
    id: root

    property int textWidth: cell
    property int textHeight: cell
    property int cell: Config.gridSize
    property int gap: 1
    property int fontSize: Config.fontSize
    property color color: "white"
    property color background: "black"
    property int capitalization: Font.MixedCase
    property color placeholderColor: "#8a8a8a"
    property string placeholder: ""
    property int maximumLength: 32767
    property alias text: entry.text
    property alias hints: entry.hints
    property alias keys: entry.keys
    property alias letterHeld: entry.letterHeld
    property bool listening: true

    signal upPressed()
    signal downPressed()
    signal dismissed()

    implicitWidth: textWidth
    implicitHeight: textHeight

    function focusField() {
        entry.focusField()
    }

    function clearFocus() {
        entry.clearFocus()
    }

    function pressFace(face) {
        entry.pressFace(face)
    }

    function edit(action) {
        entry.edit(action)
    }

    function takeCircle() {
        if (entry.letterHeld)
            entry.pressFace("circle")
        else
            dismissed()
    }

    T9Input {
        id: entry
        width: root.textWidth
        height: root.textHeight
        listening: root.listening
        cell: root.cell
        gap: root.gap
        fontSize: root.fontSize
        color: root.color
        background: root.background
        capitalization: root.capitalization
        placeholderColor: root.placeholderColor
        placeholder: root.placeholder
        maximumLength: root.maximumLength
        onUpPressed: root.upPressed()
        onDownPressed: root.downPressed()
    }

    T9Pad {
        id: pad
        visible: root.listening && !controller.keyboard
        y: root.textHeight + root.cell
        highlighted: entry.highlighted
        hints: entry.hints
        keys: entry.keys
        cell: root.cell
        gap: root.gap
        fontSize: Config.fontSize
        inList: true
    }
}
