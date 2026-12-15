import QtQuick

Item {
    id: root

    property int cell: Config.gridSize
    property int gap: 1
    property int fontSize: Config.fontSize
    property color color: "white"
    property color background: "black"
    property int capitalization: Font.MixedCase
    property color placeholderColor: "#8a8a8a"
    property string placeholder: ""
    property int maximumLength: 32767
    property alias text: field.text
    property bool listening: true
    property var keys: [
        { digit: "1", letters: ".,?!" },
        { digit: "2", letters: "ABC" },
        { digit: "3", letters: "DEF" },
        { digit: "4", letters: "GHI" },
        { digit: "5", letters: "JKL" },
        { digit: "6", letters: "MNO" },
        { digit: "7", letters: "PQRS" },
        { digit: "8", letters: "TUV" },
        { digit: "9", letters: "WXYZ" }
    ]

    signal upPressed()
    signal downPressed()

    property int highlighted: 5
    property bool hints: false

    function focusField() {
        field.forceActiveFocus()
    }

    function clearFocus() {
        field.focus = false
    }

    function slotLetter(letters, slot) {
        const chars = []
        for (let i = 0; i < letters.length; ++i) {
            if (letters[i] !== " ")
                chars.push(letters[i])
        }
        return slot < chars.length ? chars[slot] : ""
    }

    function highlightedLetters() {
        for (let i = 0; i < keys.length; ++i) {
            if (Number(keys[i].digit) === highlighted)
                return keys[i].letters
        }
        return ""
    }

    function sectorKey(x, y) {
        const mag = Math.sqrt(x * x + y * y)
        const enter = 0.5
        const leave = 0.45
        if (mag < leave)
            return 5
        if (mag < enter && highlighted === 5)
            return 5

        let angle = Math.atan2(-y, x)
        if (angle < 0)
            angle += Math.PI * 2
        const step = Math.PI / 4
        const order = [6, 3, 2, 1, 4, 7, 8, 9]
        let index = Math.round(angle / step) % 8
        if (index < 0)
            index += 8
        const nominal = order[index]
        if (highlighted === 5)
            return nominal
        if (mag < enter)
            return highlighted

        const current = order.indexOf(highlighted)
        if (current < 0)
            return nominal
        let delta = angle - current * step
        if (delta > Math.PI)
            delta -= Math.PI * 2
        if (delta < -Math.PI)
            delta += Math.PI * 2
        if (Math.abs(delta) <= step / 2 + 8 * Math.PI / 180)
            return highlighted
        return nominal
    }

    function followStick() {
        const next = sectorKey(controller.stickX, controller.stickY)
        if (next !== highlighted)
            highlighted = next
    }

    property bool letterHeld: false
    property int heldKey: -1
    property int heldSlot: 0
    property int heldPos: 0
    property int selectAnchor: -1

    function letterList(letters) {
        const chars = []
        for (let i = 0; i < letters.length; ++i) {
            if (letters[i] !== " ")
                chars.push(letters[i])
        }
        return chars
    }

    function commitLetter() {
        letterHeld = false
        heldKey = -1
        holdTimer.stop()
        field.deselect()
    }

    function selectHeld() {
        field.cursorPosition = heldPos + 1
        field.select(heldPos, heldPos + 1)
    }

    function typeCross() {
        const chars = letterList(highlightedLetters())
        if (chars.length < 1)
            return
        if (letterHeld && highlighted === heldKey) {
            heldSlot = (heldSlot + 1) % chars.length
            field.remove(heldPos, heldPos + 1)
            field.insert(heldPos, chars[heldSlot])
            selectHeld()
            holdTimer.restart()
            return
        }
        commitLetter()
        if (field.length >= maximumLength)
            return
        heldPos = field.cursorPosition
        heldSlot = 0
        heldKey = highlighted
        letterHeld = true
        field.insert(heldPos, chars[0])
        selectHeld()
        holdTimer.restart()
    }

    function highlightedDigit() {
        for (let i = 0; i < keys.length; ++i) {
            if (Number(keys[i].digit) === highlighted)
                return keys[i].digit
        }
        return ""
    }

    function dropSelection() {
        selectAnchor = -1
        if (!letterHeld)
            field.deselect()
    }

    function place(pos, selecting) {
        pos = Math.max(0, Math.min(field.length, pos))
        if (selecting) {
            if (selectAnchor < 0)
                selectAnchor = field.cursorPosition
            field.select(selectAnchor, pos)
            return
        }
        selectAnchor = -1
        field.deselect()
        field.cursorPosition = pos
    }

    function paste() {
        commitLetter()
        var text = steam.clipboardText().replace(/\r?\n/g, " ")
        if (text.length === 0)
            return
        if (field.selectionStart !== field.selectionEnd)
            field.remove(field.selectionStart, field.selectionEnd)
        var room = maximumLength - field.length
        if (room < 1)
            return
        if (text.length > room)
            text = text.substring(0, room)
        field.insert(field.cursorPosition, text)
    }

    function typeNumber() {
        commitLetter()
        const digit = highlightedDigit()
        if (digit.length === 0 || field.length >= maximumLength)
            return
        if (field.selectionStart !== field.selectionEnd)
            field.remove(field.selectionStart, field.selectionEnd)
        field.insert(field.cursorPosition, digit)
    }

    function confirm() {
        if (letterHeld)
            commitLetter()
    }

    function cancel() {
        if (!letterHeld)
            return
        field.remove(heldPos, heldPos + 1)
        letterHeld = false
        heldKey = -1
        holdTimer.stop()
        field.deselect()
        field.cursorPosition = heldPos
    }

    function backspace() {
        if (letterHeld) {
            cancel()
            return
        }
        if (field.selectionStart !== field.selectionEnd) {
            var at = field.selectionStart
            field.remove(field.selectionStart, field.selectionEnd)
            field.cursorPosition = at
            selectAnchor = -1
            return
        }
        if (field.cursorPosition > 0)
            field.remove(field.cursorPosition - 1, field.cursorPosition)
    }

    function edit(action) {
        const selecting = controller.l1Held
        if (letterHeld && action !== "confirm" && action !== "cancel" && action !== "backspace")
            commitLetter()
        if (action === "left")
            place(field.cursorPosition - 1, selecting)
        else if (action === "right")
            place(field.cursorPosition + 1, selecting)
        else if (action === "up")
            place(0, selecting)
        else if (action === "down")
            place(field.length, selecting)
        else if (action === "backspace")
            backspace()
        else if (action === "paste")
            paste()
        else if (action === "confirm")
            confirm()
        else if (action === "cancel")
            cancel()
        else if (action === "number")
            typeNumber()
    }

    function pressFace(face) {
        if (face === "cross") {
            typeCross()
            return
        }
        if (face === "triangle") {
            edit("number")
            return
        }
        if (face === "square") {
            edit("confirm")
            return
        }
        if (face === "circle")
            edit("cancel")
    }

    onHighlightedChanged: {
        if (letterHeld && highlighted !== heldKey)
            commitLetter()
    }

    Timer {
        id: holdTimer
        interval: Config.letterHold
        onTriggered: root.commitLetter()
    }

    Connections {
        target: controller
        function onStickChanged() {
            if (root.listening)
                root.followStick()
        }
        function onCreatePressed() {
            if (root.listening)
                root.hints = !root.hints
        }
    }

    Component.onCompleted: {
        if (listening)
            followStick()
    }
    onListeningChanged: {
        if (listening)
            followStick()
    }

    Rectangle {
        anchors.fill: parent
        color: root.background

        Text {
            anchors.fill: parent
            anchors.leftMargin: Config.padding
            anchors.rightMargin: Config.padding
            visible: field.text.length === 0 && root.placeholder.length > 0
            text: root.placeholder
            color: root.placeholderColor
            verticalAlignment: Text.AlignVCenter
            font.family: Config.font
            font.pixelSize: root.fontSize
            font.bold: false
            font.capitalization: root.capitalization
        }

        TextInput {
            id: field
            anchors.fill: parent
            anchors.leftMargin: Config.padding
            anchors.rightMargin: Config.padding
            color: root.color
            clip: true
            verticalAlignment: TextInput.AlignVCenter
            font.family: Config.font
            font.pixelSize: root.fontSize
            font.bold: false
            font.capitalization: root.capitalization
            maximumLength: root.maximumLength
            selectByMouse: true
            selectionColor: Config.colorActive
            selectedTextColor: Config.colorBackground
            Keys.onDownPressed: function (event) {
                root.downPressed()
                event.accepted = true
            }
            Keys.onUpPressed: function (event) {
                root.upPressed()
                event.accepted = true
            }
        }
    }
}
