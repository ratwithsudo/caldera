import QtQuick

Item {
    id: root

    property int textX: 0
    property int textY: 0
    property int textWidth: cell
    property int textHeight: cell
    property string side: "right"
    property string align: "start"
    property int cell: Config.gridSize
    property int gap: 1
    property int fontSize: Config.fontSize
    property color color: "white"
    property color placeholderColor: "#8a8a8a"
    property string placeholder: ""
    property int maximumLength: 32767
    property alias text: entry.text
    property alias hints: entry.hints
    property alias keys: entry.keys
    property bool listening: true

    signal upPressed()
    signal downPressed()

    readonly property int padWidth: 8 * cell + 5 * gap
    readonly property int padHeight: 7 * cell + 6 * gap + Config.padding * 2
    readonly property int dock: cell + 2 * gap
    readonly property int keypadX: {
        if (side === "left")
            return textX - dock - padWidth
        if (side === "right")
            return textX + textWidth + dock
        if (align === "end")
            return textX + textWidth - padWidth
        if (align === "center")
            return textX + Math.round((textWidth - padWidth) / 2)
        return textX
    }
    readonly property int keypadY: {
        if (side === "top")
            return textY - dock - padHeight
        if (side === "bottom")
            return textY + textHeight + dock
        if (align === "end")
            return textY + textHeight - padHeight
        if (align === "center")
            return textY + Math.round((textHeight - padHeight) / 2)
        return textY
    }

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

    T9Input {
        id: entry
        x: root.textX
        y: root.textY
        width: root.textWidth
        height: root.textHeight
        listening: root.listening
        cell: root.cell
        gap: root.gap
        fontSize: root.fontSize
        color: root.color
        background: "black"
        placeholderColor: root.placeholderColor
        placeholder: root.placeholder
        maximumLength: root.maximumLength
        onUpPressed: root.upPressed()
        onDownPressed: root.downPressed()
    }

    T9Pad {
        x: root.keypadX
        y: root.keypadY
        highlighted: entry.highlighted
        hints: entry.hints
        keys: entry.keys
        cell: root.cell
        gap: root.gap
        fontSize: Config.fontSize
    }
}
