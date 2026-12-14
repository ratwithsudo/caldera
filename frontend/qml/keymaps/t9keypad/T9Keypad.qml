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
    property alias text: field.text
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

    readonly property int keySize: 2 * cell + gap
    readonly property int primeSize: 2 * (cell + gap)
    readonly property int padSize: 6 * cell + 5 * gap
    readonly property int dock: cell + 2 * gap
    readonly property int keypadX: {
        if (side === "left")
            return textX - dock - padSize
        if (side === "right")
            return textX + textWidth + dock
        if (align === "end")
            return textX + textWidth - padSize
        if (align === "center")
            return textX + Math.round((textWidth - padSize) / 2)
        return textX
    }
    readonly property int keypadY: {
        if (side === "top")
            return textY - dock - padSize
        if (side === "bottom")
            return textY + textHeight + dock
        if (align === "end")
            return textY + textHeight - padSize
        if (align === "center")
            return textY + Math.round((textHeight - padSize) / 2)
        return textY
    }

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

    function pressFace(face) {
        if (face === "cross") {
            typeCross()
            return
        }
        const slot = face === "square" ? 0 : face === "triangle" ? 1 : face === "circle" ? 2 : -1
        if (slot < 0)
            return
        commitLetter()
        const letter = slotLetter(highlightedLetters(), slot)
        if (letter.length === 0 || field.length >= maximumLength)
            return
        field.insert(field.cursorPosition, letter)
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
            root.followStick()
        }
        function onCreatePressed() {
            root.hints = !root.hints
        }
    }

    Component.onCompleted: followStick()

    Rectangle {
        id: textBox
        x: root.textX
        y: root.textY
        width: root.textWidth
        height: root.textHeight
        color: "black"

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

    Item {
        x: root.keypadX
        y: root.keypadY
        width: root.padSize
        height: root.padSize

        Rectangle {
            anchors.fill: parent
            color: Config.colorSurface
        }

        Rectangle {
            visible: root.hints
            z: 2
            anchors.fill: parent
            color: Config.colorSurface
        }

        Grid {
            visible: root.hints
            z: 3
            anchors.centerIn: parent
            columns: 2
            columnSpacing: root.cell + root.gap
            rowSpacing: root.cell + root.gap

            DualSenseKeymap {
                input: "stick"
                label: "SELECT KEY"
                color: Config.colorPrimary
                cell: root.cell
                gap: root.gap
            }

            DualSenseKeymap {
                input: "cross"
                label: "TYPE"
                color: Config.colorPrimary
                cell: root.cell
                gap: root.gap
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
                x: column * root.primeSize
                y: row * root.primeSize
                digit: modelData.digit
                letters: modelData.letters
                highlighted: Number(modelData.digit) === root.highlighted
                cell: root.cell
                gap: root.gap
                fontSize: root.fontSize
            }
        }
    }
}
