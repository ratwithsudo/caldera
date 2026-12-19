import QtQuick
import QtQuick.Dialogs

Item {
    id: root
    required property int cell
    required property int gap
    required property var board

    readonly property int columns: 12
    readonly property int rows: 11
    readonly property int panelWidth: columns * cell + (columns - 1) * gap
    readonly property int panelHeight: rows * cell + (rows - 1) * gap
    readonly property int panelPad: Config.cardEdge
    readonly property int centerBandWidth: 4 * cell + 3 * gap
    readonly property int centerBandX: (panelWidth - centerBandWidth) / 2
    readonly property int innerWidth: panelWidth - panelPad * 2
    readonly property int panelLeft: board.cellOrigin(columnFor((width - panelWidth) / 2), 0).x
    readonly property int panelTop: board.cellOrigin(0, 2).y
    readonly property real focusCenterX: panelLeft + panelWidth / 2
    readonly property real focusCenterY: panelTop + panelHeight / 2
    property string mode: "add"
    readonly property var labels: mode === "unpack"
                                 ? (Config.windows ? ["SETUP FILE", "DIRECTORY", "CONFIRM"]
                                                   : ["SETUP FILE", "DIRECTORY", "PROTON", "CONFIRM"])
                                 : (Config.windows ? ["NAME", "EXECUTABLE", "ARGUMENTS", "CONFIRM"]
                                                   : ["NAME", "EXECUTABLE", "PROTON", "ARGUMENTS", "CONFIRM"])

    property string gameName: ""
    property string executablePath: ""
    property string setupPath: ""
    property string unpackPath: ""
    property string arguments: ""
    property double igdbId: 0
    property int focusedIndex: 0
    property int protonIndex: 0
    property bool editing: false
    property var textFace: function() {}
    property var textEdit: function() {}
    property var textCircle: function() {}

    function pressFace(face) {
        if (face === "circle")
            textCircle()
        else
            textFace(face)
    }

    function edit(action) {
        textEdit(action)
    }

    function columnFor(windowX) {
        var pitch = board.cell + board.gap
        if (pitch <= 0)
            return 0
        var originX = (board.width - board.boardWidth) / 2
        var column = Math.floor((windowX - originX) / pitch + 1e-6) - 1
        return column < 0 ? 0 : column
    }

    function open(name, id) {
        mode = "add"
        gameName = name
        igdbId = id
        executablePath = ""
        setupPath = ""
        unpackPath = ""
        arguments = ""
        focusedIndex = 0
        protonIndex = 0
        editing = false
        proton.refresh()
        applyDefaults()
        visible = true
    }

    function openUnpack(name) {
        mode = "unpack"
        gameName = name
        igdbId = 0
        executablePath = ""
        setupPath = ""
        unpackPath = ""
        arguments = ""
        focusedIndex = 0
        protonIndex = 0
        editing = false
        proton.refresh()
        applyDefaults()
        visible = true
    }

    function applyDefaults() {
        if (mode === "unpack")
            unpackPath = appSettings.gameFolder
        var name = appSettings.proton
        if (name.length < 1 || proton.indexOf(name) < 0)
            name = proton.latest()
        var at = proton.indexOf(name)
        protonIndex = at >= 0 ? at : 0
    }

    function close() {
        editing = false
        visible = false
    }

    function moveFocus(delta) {
        var next = focusedIndex + delta
        if (next < 0 || next > labels.length - 1)
            return
        editing = false
        focusedIndex = next
    }

    function fieldAt(index) {
        return labels[index] || ""
    }

    function textEntryAt(index) {
        var field = fieldAt(index)
        return field === "NAME" || field === "EXECUTABLE" || field === "ARGUMENTS" || field === "SETUP FILE" || field === "DIRECTORY"
    }

    readonly property int keypadHeight: Config.keypadBlock(cell, gap)
    readonly property int rowFocusHeight: editing && textEntryAt(focusedIndex)
                                          ? 4 * cell + keypadHeight
                                          : 4 * cell + 3 * gap

    function valueFor(index) {
        proton.count
        var field = fieldAt(index)
        if (field === "NAME")
            return gameName
        if (field === "EXECUTABLE")
            return executablePath
        if (field === "SETUP FILE")
            return setupPath
        if (field === "DIRECTORY")
            return unpackPath
        if (field === "PROTON")
            return proton.count > 0 ? proton.name(protonIndex) : ""
        if (field === "ARGUMENTS")
            return arguments
        return ""
    }

    function setValue(index, text) {
        var field = fieldAt(index)
        if (field === "NAME")
            gameName = text
        else if (field === "EXECUTABLE")
            executablePath = text
        else if (field === "SETUP FILE")
            setupPath = text
        else if (field === "DIRECTORY")
            unpackPath = text
        else if (field === "ARGUMENTS")
            arguments = text
    }

    function beginEdit() {
        var field = fieldAt(focusedIndex)
        if (field !== "NAME" && field !== "EXECUTABLE" && field !== "ARGUMENTS" && field !== "SETUP FILE" && field !== "DIRECTORY")
            return
        editing = true
    }

    function stopEdit() {
        editing = false
    }

    function pickFile() {
        var field = fieldAt(focusedIndex)
        if (field === "DIRECTORY") {
            if (unpackPath.length > 0)
                folderDialog.currentFolder = "file://" + encodeURI(unpackPath)
            folderDialog.open()
            return
        }
        if (field !== "EXECUTABLE" && field !== "SETUP FILE")
            return
        fileDialog.open()
    }

    function protonName() {
        if (Config.windows)
            return ""
        return proton.count > 0 ? proton.name(protonIndex) : ""
    }

    function ready() {
        if (mode === "unpack")
            return setupPath.trim().length > 0 && unpackPath.trim().length > 0
        return gameName.trim().length > 0
    }

    function activate() {
        var field = fieldAt(focusedIndex)
        if (field === "PROTON") {
            if (proton.count < 1)
                return false
            protonIndex = (protonIndex + 1) % proton.count
            return false
        }
        if (field === "CONFIRM")
            return ready()
        return false
    }

    function localPath(fileUrl) {
        var text = fileUrl.toString()
        if (text.indexOf("file://") === 0)
            return decodeURIComponent(text.slice(7))
        return text
    }

    FileDialog {
        id: fileDialog
        title: root.mode === "unpack" ? "Choose a setup file" : "Choose an executable"
        fileMode: FileDialog.OpenFile
        nameFilters: root.mode === "unpack" ? ["Setup files (*.exe *.msi)", "All files (*)"] : ["All files (*)"]
        onAccepted: {
            var path = root.localPath(selectedFile)
            if (root.mode === "unpack")
                root.setupPath = path
            else
                root.executablePath = path
        }
    }

    FolderDialog {
        id: folderDialog
        title: "Choose a directory"
        onAccepted: root.unpackPath = root.localPath(selectedFolder)
    }

    Rectangle {
        id: panel
        x: root.panelLeft
        y: root.panelTop
        width: root.panelWidth
        height: root.panelHeight
        color: "black"

        Text {
            id: header
            x: root.centerBandX
            y: root.panelPad
            width: root.centerBandWidth
            height: root.cell
            text: root.mode === "unpack" ? "UNPACK" : "ADD GAME"
            color: "white"
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            font.family: Config.font
            font.pixelSize: Config.fontSize
            font.bold: true
        }

        Rectangle {
            x: header.x + (header.width - header.contentWidth) / 2
            y: header.y + header.height - 2
            width: header.contentWidth
            height: 2
            color: Config.colorActive
        }

        Item {
            id: results
            x: root.panelPad
            y: header.y + header.height + root.gap
            width: Config.listWidth
            height: panel.height - y - root.panelPad
            clip: true

            Repeater {
                model: root.labels.length

                Item {
                    id: row
                    required property int index
                    readonly property bool focused: index === root.focusedIndex
                    readonly property string field: root.fieldAt(index)
                    readonly property bool textEntry: field === "NAME" || field === "EXECUTABLE" || field === "ARGUMENTS" || field === "SETUP FILE" || field === "DIRECTORY"
                    z: focused ? 1 : 0
                    readonly property int pitch: root.cell + root.gap
                    readonly property int focusHeight: root.rowFocusHeight
                    width: results.width
                    height: focused ? focusHeight : root.cell
                    y: {
                        root.focusedIndex
                        const focus = root.focusedIndex
                        const normalBefore = index - (focus < index ? 1 : 0)
                        const focusedBefore = focus < index ? 1 : 0
                        return normalBefore * pitch + focusedBefore * (focusHeight + root.gap)
                    }

                    Rectangle {
                        anchors.fill: parent
                        color: row.focused ? Config.colorActive : "transparent"
                    }
                    opacity: {
                        if (root.mode === "unpack")
                            return 1
                        const steps = Math.abs(index - root.focusedIndex)
                        const maxSteps = root.labels.length - 1
                        return maxSteps > 0 ? 1 - steps / maxSteps : 1
                    }

                    Text {
                        visible: !row.focused
                        anchors.fill: parent
                        anchors.leftMargin: Config.blockPadding
                        anchors.rightMargin: Config.blockPadding
                        text: root.labels[row.index]
                        color: "white"
                        verticalAlignment: Text.AlignVCenter
                        wrapMode: Text.NoWrap
                        elide: Text.ElideRight
                        font.family: Config.font
                        font.pixelSize: Config.fontSize
                        font.capitalization: Font.AllUppercase
                    }

                    FontMetrics {
                        id: fieldMetrics
                        font.family: Config.font
                        font.pixelSize: Config.fontSize
                    }

                    Column {
                        id: detail
                        visible: row.focused
                        width: parent.width
                        x: 0
                        y: root.editing && row.textEntry ? Config.blockPadding : Math.round((parent.height - height) / 2)
                        spacing: Config.margin

                        Text {
                            x: Config.blockPadding
                            width: parent.width - Config.blockPadding * 2
                            text: root.labels[row.index]
                            color: "black"
                            wrapMode: Text.Wrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                            font.family: Config.font
                            font.pixelSize: Config.fontSize * 3
                            font.bold: true
                            font.capitalization: Font.AllUppercase
                        }

                        Text {
                            x: Config.blockPadding
                            width: parent.width - Config.blockPadding * 2
                            visible: !root.editing && text.length > 0
                            text: root.valueFor(row.index)
                            color: "black"
                            wrapMode: Text.Wrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                            font.family: Config.font
                            font.pixelSize: Config.fontSize
                            font.capitalization: Font.AllUppercase
                        }

                        T9KeypadBelow {
                            id: editor
                            width: parent.width
                            visible: root.editing && row.focused && row.textEntry
                            textWidth: width
                            textHeight: Math.max(1, Math.ceil(fieldMetrics.height))
                            color: "black"
                            background: "transparent"
                            capitalization: Font.AllUppercase
                            fontSize: Config.fontSize
                            cell: root.cell
                            gap: root.gap
                            listening: visible
                            onVisibleChanged: {
                                if (!visible)
                                    return
                                text = root.valueFor(row.index)
                                focusField()
                                root.textFace = function(face) { editor.pressFace(face) }
                                root.textEdit = function(action) { editor.edit(action) }
                                root.textCircle = function() { editor.takeCircle() }
                            }
                            onTextChanged: {
                                if (visible)
                                    root.setValue(row.index, text)
                            }
                            onDismissed: root.stopEdit()
                            onUpPressed: root.moveFocus(-1)
                            onDownPressed: root.moveFocus(1)
                        }

                        Row {
                            spacing: Config.margin

                            DualSenseKeymap {
                                visible: !root.editing && row.textEntry
                                input: "triangle"
                                label: "INPUT TEXT"
                                color: "black"
                                cell: root.cell
                                gap: root.gap
                            }
                            DualSenseKeymap {
                                visible: !root.editing && (row.field === "EXECUTABLE" || row.field === "SETUP FILE" || row.field === "DIRECTORY")
                                input: "square"
                                label: row.field === "DIRECTORY" ? "FOLDER" : "FILE"
                                color: "black"
                                cell: root.cell
                                gap: root.gap
                            }
                            DualSenseKeymap {
                                visible: row.field === "PROTON"
                                input: "cross"
                                label: "NEXT"
                                color: "black"
                                cell: root.cell
                                gap: root.gap
                            }
                            DualSenseKeymap {
                                visible: row.field === "CONFIRM"
                                input: "cross"
                                label: "CONFIRM"
                                color: "black"
                                cell: root.cell
                                gap: root.gap
                            }
                        }
                    }
                }
            }
        }
    }
}
