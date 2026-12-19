import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs

Pane {
    id: root

    required property int gameIndex
    required property int cell
    required property int gap
    property bool shown: true
    padding: 0

    property bool changing: false
    property bool pickingExe: false
    property bool editingPath: false
    property bool editingText: false
    property bool dropOpen: false
    readonly property bool itemChanging: changing || editingPath || editingText || dropOpen || confirmingDelete
    readonly property bool typing: editingPath || editingText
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
    property int dropIndex: 0
    property int pageIndex: 0
    readonly property var pageNames: ["APPEARANCE", "CONFIG"]
    property bool confirmingDelete: false
    signal deleted()

    property int itemIndex: 0
    property int configIndex: 0
    readonly property var configFields: Config.windows
                                        ? ["GAME NAME", "EXE LOCATION", "ARGUMENTS", "DELETE GAME"]
                                        : ["GAME NAME", "EXE LOCATION", "PROTON", "ARGUMENTS", "DELETE GAME"]
    readonly property int protonField: Config.windows ? -1 : 2
    readonly property int argumentsField: Config.windows ? 2 : 3
    readonly property int deleteField: Config.windows ? 3 : 4
    readonly property int itemCount: 3
    property int revision: 0
    property int backgroundFocus: 0
    property int posterFocus: 0
    property int logoFocus: 0
    readonly property int imageIndex: itemIndex === 0 ? backgroundFocus : itemIndex === 1 ? posterFocus : logoFocus
    readonly property var itemNames: ["BACKGROUND IMAGE", "POSTER", "LOGO"]

    readonly property int headerHeight: cell
    readonly property int listY: 2 * (cell + gap)
    readonly property int listWidth: Config.listWidth
    readonly property int rowPitch: cell + gap
    readonly property int rowFocusHeight: 6 * cell + 5 * gap
    readonly property int configFocusHeight: 2 * cell + gap
    readonly property int keypadHeight: Config.keypadBlock(cell, gap)
    readonly property int editRowHeight: configFocusHeight + cell + keypadHeight
    readonly property int menuWindow: 5
    readonly property var protonList: {
        var names = []
        var count = proton.count
        for (var i = 0; i < count; ++i)
            names.push(proton.name(i))
        return names
    }
    readonly property int dropRowHeight: {
        var shown = Math.min(menuWindow, protonList.length)
        if (!dropOpen || shown < 1)
            return configFocusHeight
        return configFocusHeight + gap + shown * cell + (shown - 1) * gap
    }
    readonly property int restWidth: Math.round(cell / 2)
    readonly property int restHeight: 2 * cell + gap
    readonly property int chosenWidth: 4 * cell + 3 * gap
    readonly property int chosenHeight: 4 * cell + 3 * gap

    function countFor(item) {
        const tick = revision
        const game = gameIndex
        if (item === 1)
            return steam.posterCount(game)
        if (item === 2)
            return steam.logoCount(game)
        return steam.backgroundCount(game)
    }

    function focusFor(item) {
        if (item === 1)
            return posterFocus
        if (item === 2)
            return logoFocus
        return backgroundFocus
    }

    function urlFor(item, index) {
        if (item === 1)
            return steam.posterAt(gameIndex, index)
        if (item === 2)
            return steam.logoAt(gameIndex, index)
        return steam.background(gameIndex, index)
    }

    function resolutionFor(item) {
        const focus = focusFor(item)
        const count = countFor(item)
        if (focus >= count)
            return ""
        return steam.imageResolution(urlFor(item, focus))
    }

    function savedIndex(item) {
        var count = item === 1 ? steam.posterCount(gameIndex) : item === 2 ? steam.logoCount(gameIndex) : steam.backgroundCount(gameIndex)
        var current = item === 1 ? steam.posterIndex(gameIndex) : item === 2 ? steam.logoIndex(gameIndex) : steam.backgroundIndex(gameIndex)
        return count <= 0 ? 0 : Math.min(current, count - 1)
    }

    function focusImage(index) {
        if (itemIndex === 0)
            backgroundFocus = index
        else if (itemIndex === 1)
            posterFocus = index
        else
            logoFocus = index
    }

    function rowY(index) {
        var focus = itemIndex
        var normalBefore = index - (focus < index ? 1 : 0)
        var focusedBefore = focus < index ? 1 : 0
        return normalBefore * rowPitch + focusedBefore * (rowFocusHeight + gap)
    }

    readonly property real focusCenterX: leftPadding + listWidth / 2
    readonly property real focusCenterY: pageIndex === 0
                                         ? topPadding + listY + rowY(itemIndex) + rowFocusHeight / 2
                                         : topPadding + listY + configRowY(configIndex) + configListFocusHeight / 2
    readonly property int configListFocusHeight: configIndex === protonField ? dropRowHeight : (typing ? editRowHeight : configFocusHeight)

    function configRowY(index) {
        var focus = configIndex
        var focusHeight = configListFocusHeight
        var normalBefore = index - (focus < index ? 1 : 0)
        var focusedBefore = focus < index ? 1 : 0
        return normalBefore * rowPitch + focusedBefore * (focusHeight + gap)
    }

    function resetModes() {
        changing = false
        editingPath = false
        editingText = false
        dropOpen = false
        confirmingDelete = false
    }

    function showPage(index) {
        pageIndex = index
        resetModes()
    }

    function cyclePage(delta) {
        var count = pageNames.length
        var next = pageIndex + delta
        if (next < 0)
            next = count - 1
        else if (next >= count)
            next = 0
        showPage(next)
    }

    function open() {
        steam.beginConfigEdit(gameIndex)
        proton.refresh()
        showPage(0)
        itemIndex = 0
        configIndex = 0
        backgroundFocus = savedIndex(0)
        posterFocus = savedIndex(1)
        logoFocus = savedIndex(2)
    }

    function saveAndExit() {
        steam.saveConfigEdit()
    }

    function exitNoSave() {
        steam.discardConfigEdit()
    }

    function activate() {
        if (pageIndex === 1) {
            if (configIndex !== deleteField)
                return
            if (!confirmingDelete) {
                confirmingDelete = true
                return
            }
            if (steam.removeGame(gameIndex))
                root.deleted()
            confirmingDelete = false
            return
        }
        if (pageIndex !== 0)
            return
        if (!changing) {
            changing = true
            return
        }
        if (imageIndex >= countFor(itemIndex)) {
            fileDialog.open()
            return
        }
        if (itemIndex === 0)
            steam.selectBackground(gameIndex, imageIndex)
        else if (itemIndex === 1)
            steam.selectPoster(gameIndex, imageIndex)
        else
            steam.selectLogo(gameIndex, imageIndex)
        changing = false
    }

    function cancelChange() {
        if (!changing)
            return false
        focusImage(savedIndex(itemIndex))
        changing = false
        return true
    }

    function importPicked(fileUrl) {
        var count = countFor(itemIndex)
        var ok = false
        if (itemIndex === 0)
            ok = steam.addBackground(gameIndex, fileUrl)
        else if (itemIndex === 1)
            ok = steam.addPoster(gameIndex, fileUrl)
        else
            ok = steam.addLogo(gameIndex, fileUrl)
        if (ok)
            focusImage(count)
    }

    function fieldValue(index) {
        if (index === 0)
            return steam.name(gameIndex)
        if (index === 1)
            return steam.executable(gameIndex)
        if (index === protonField)
            return steam.protonName(gameIndex)
        return steam.arguments(gameIndex)
    }

    function textColumn(index) {
        return index === 0 ? "name" : "arguments"
    }

    function editText() {
        if (pageIndex !== 1 || (configIndex !== 0 && configIndex !== argumentsField))
            return false
        editingText = true
        return true
    }

    function editPath() {
        if (pageIndex !== 1 || configIndex !== 1)
            return false
        editingPath = true
        return true
    }

    function pastePath() {
        if (pageIndex !== 1 || configIndex !== 1)
            return false
        var text = steam.clipboardText().trim()
        if (text.length === 0)
            return true
        steam.setGameText(gameIndex, "executable", text)
        editingPath = false
        return true
    }

    function pickExecutable() {
        if (pageIndex !== 1 || configIndex !== 1)
            return false
        pickingExe = true
        fileDialog.title = "Choose an executable"
        fileDialog.nameFilters = ["All files (*)"]
        fileDialog.open()
        return true
    }

    function changeDrop() {
        if (pageIndex !== 1 || configIndex !== protonField)
            return false
        if (protonList.length < 1)
            return true
        if (!dropOpen) {
            dropIndex = 0
            var current = steam.protonName(gameIndex)
            for (var i = 0; i < protonList.length; ++i) {
                if (protonList[i] === current) {
                    dropIndex = i
                    break
                }
            }
            dropOpen = true
            return true
        }
        steam.setGameText(gameIndex, "proton", protonList[dropIndex])
        dropOpen = false
        return true
    }

    function moveDrop(delta) {
        if (!dropOpen || protonList.length < 1)
            return false
        var next = dropIndex + delta
        if (next < 0 || next >= protonList.length)
            return true
        dropIndex = next
        return true
    }

    function cancelDrop() {
        if (!dropOpen)
            return false
        dropOpen = false
        return true
    }

    function cancelDelete() {
        if (!confirmingDelete)
            return false
        confirmingDelete = false
        return true
    }

    function moveItem(delta) {
        if (changing || moveDrop(delta))
            return
        if (pageIndex === 1) {
            var next = configIndex + delta
            if (next < 0 || next >= configFields.length)
                return
            editingPath = false
            editingText = false
            confirmingDelete = false
            configIndex = next
            return
        }
        var nextItem = itemIndex + delta
        if (nextItem < 0 || nextItem >= itemCount)
            return
        itemIndex = nextItem
    }

    function moveImage(delta) {
        if (pageIndex !== 0 || !changing)
            return
        var count = countFor(itemIndex) + 1
        if (count < 1)
            return
        focusImage((imageIndex + (delta % count) + count) % count)
    }

    Connections {
        target: steam
        function onImagesChanged() {
            root.revision++
        }
    }

    FileDialog {
        id: fileDialog
        title: "Choose an image"
        fileMode: FileDialog.OpenFile
        nameFilters: ["Images (*.png *.jpg *.jpeg *.webp *.bmp)"]
        onAccepted: {
            var path = selectedFile.toString()
            if (path.indexOf("file://") === 0)
                path = decodeURIComponent(path.slice(7))
            if (root.pickingExe) {
                root.pickingExe = false
                fileDialog.nameFilters = ["Images (*.png *.jpg *.jpeg *.webp *.bmp)"]
                steam.setGameText(root.gameIndex, "executable", path)
                return
            }
            root.importPicked(selectedFile)
        }
        onRejected: {
            if (root.pickingExe) {
                root.pickingExe = false
                nameFilters = ["Images (*.png *.jpg *.jpeg *.webp *.bmp)"]
            }
        }
    }

    background: Item {
        Rectangle {
            anchors.fill: parent
            color: "black"
        }

        Rectangle {
            enabled: false
            visible: root.shown
            x: -4 * (root.cell + root.gap)
            y: 0
            width: 4 * (root.cell + root.gap)
            height: parent.height
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "#00000000" }
                GradientStop { position: 0.5; color: "#1A000000" }
                GradientStop { position: 1.0; color: "#40000000" }
            }
        }
    }

    Item {
        x: 0
        y: 0
        width: parent.width
        height: root.headerHeight

        DualSenseKeymap {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            input: "l1"
            color: "white"
            cell: root.cell
            gap: root.gap
        }

        Row {
            x: (root.listWidth - width) / 2
            anchors.verticalCenter: parent.verticalCenter
            spacing: root.cell

            Repeater {
                model: root.pageNames

                Text {
                    required property int index
                    required property string modelData
                    text: modelData
                    color: index === root.pageIndex ? "white" : Config.colorInactive
                    font.family: Config.font
                    font.pixelSize: index === root.pageIndex ? Config.fontSize * 2 : Config.fontSize
                    font.bold: index === root.pageIndex
                    font.capitalization: Font.AllUppercase
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
        }

        DualSenseKeymap {
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            input: "r1"
            color: "white"
            cell: root.cell
            gap: root.gap
        }
    }

    Component {
        id: appearanceRow

        Item {
            id: row
            property int index: 0
            property bool focused: false

            readonly property int pictures: root.countFor(index)
            readonly property int chosen: root.focusFor(index)
            readonly property int shown: root.changing ? chosen : root.savedIndex(index)
            readonly property bool adding: root.changing && chosen >= pictures
            readonly property int slots: pictures + 1
            readonly property int stripHeight: frame.height
            readonly property int stripWidth: {
                let width = 0
                for (let i = 0; i < slots; ++i) {
                    width += (i === chosen ? root.chosenWidth : root.restWidth)
                    if (i + 1 < slots)
                        width += root.gap
                }
                return width
            }

            Text {
                visible: !focused
                anchors.fill: parent
                anchors.leftMargin: root.cell + root.gap
                anchors.rightMargin: Config.padding
                text: root.itemNames[index]
                color: "white"
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
                font.family: Config.font
                font.pixelSize: Config.fontSize
                font.capitalization: Font.AllUppercase
            }

            Item {
                visible: focused
                anchors.fill: parent
                anchors.margins: Config.blockPadding

                Text {
                    id: label
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    text: root.itemNames[index]
                    color: "black"
                    elide: Text.ElideRight
                    font.family: Config.font
                    font.pixelSize: Config.fontSize
                    font.capitalization: Font.AllUppercase
                }

                Text {
                    id: caption
                    anchors.left: parent.left
                    anchors.right: changePrompt.left
                    anchors.rightMargin: Config.margin
                    anchors.bottom: parent.bottom
                    text: root.resolutionFor(index)
                    color: "black"
                    elide: Text.ElideRight
                    font.family: Config.font
                    font.pixelSize: Config.fontSize
                    font.capitalization: Font.AllUppercase
                }

                DualSenseKeymap {
                    id: changePrompt
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    input: "cross"
                    label: "CHANGE"
                    color: "black"
                    cell: root.cell
                    gap: root.gap
                }

                Item {
                    id: frame
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: label.bottom
                    anchors.topMargin: Config.blockPadding
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: Math.max(caption.implicitHeight, changePrompt.height) + Config.blockPadding
                    clip: true

                    Image {
                        anchors.fill: parent
                        visible: !root.changing && shown < pictures
                        source: shown < pictures ? root.urlFor(index, shown) : ""
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                    }

                    Item {
                        id: strip
                        visible: root.changing
                        anchors.fill: parent
                        clip: true

                        Item {
                            width: row.stripWidth
                            height: root.chosenHeight
                            anchors.verticalCenter: parent.verticalCenter
                            x: (strip.width - root.chosenWidth) / 2 - row.chosen * (root.restWidth + root.gap)

                            Repeater {
                                model: row.slots

                                Item {
                                    id: slot
                                    required property int index
                                    readonly property bool adding: index === row.pictures
                                    readonly property bool chosen: index === row.chosen

                                    x: {
                                        const focus = row.chosen
                                        let pos = 0
                                        for (let i = 0; i < index; ++i)
                                            pos += (i === focus ? root.chosenWidth : root.restWidth) + root.gap
                                        return pos
                                    }
                                    width: chosen ? root.chosenWidth : root.restWidth
                                    height: chosen ? root.chosenHeight : root.restHeight
                                    anchors.verticalCenter: parent.verticalCenter
                                    clip: true
                                    opacity: {
                                        const steps = Math.abs(index - row.chosen)
                                        const maxSteps = row.slots - 1
                                        return maxSteps > 0 ? 1 - steps / maxSteps : 1
                                    }

                                    Image {
                                        anchors.fill: parent
                                        visible: !slot.adding
                                        source: slot.adding ? "" : root.urlFor(row.index, index)
                                        fillMode: Image.PreserveAspectCrop
                                        asynchronous: true
                                    }

                                    Image {
                                        anchors.centerIn: parent
                                        visible: slot.adding
                                        width: Config.fontSize
                                        height: Config.fontSize
                                        source: "qrc:/images/cross.png"
                                        fillMode: Image.PreserveAspectFit
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    List {
        id: rows
        visible: root.pageIndex === 0
        x: 0
        y: root.listY
        width: root.listWidth
        height: parent.height - root.listY
        clip: true
        count: root.itemCount
        currentIndex: root.itemIndex
        cell: root.cell
        gap: root.gap
        focusHeight: root.rowFocusHeight
        delegate: appearanceRow
    }

    Component {
        id: configRow

        Item {
            property int index: 0
            property bool focused: false

            width: parent ? parent.width : root.listWidth
            height: parent ? parent.height : root.cell

            EntryList {
                id: pathEditor
                visible: index === 1
                anchors.fill: parent
                label: root.configFields[index]
                value: root.fieldValue(index)
                focused: parent.focused
                editing: root.editingPath && index === 1 && parent.focused
                capitalization: Font.MixedCase
                prompts: [
                    { input: "square", label: "CHOOSE FILE" },
                    { input: "triangle", label: "PASTE" },
                    { input: "cross", label: "OPEN KEYPAD" }
                ]
                cell: root.cell
                gap: root.gap
                onEditingChanged: {
                    if (!editing)
                        return
                    root.textFace = function(face) { pathEditor.pressFace(face) }
                    root.textEdit = function(action) { pathEditor.edit(action) }
                    root.textCircle = function() { pathEditor.takeCircle() }
                }
                onEditFinished: function (text) {
                    if (index === 1)
                        steam.setGameText(root.gameIndex, "executable", text)
                }
                onDismissed: root.editingPath = false
            }

            DropList {
                visible: index === root.protonField
                anchors.fill: parent
                label: root.configFields[index]
                value: root.fieldValue(index)
                options: root.protonList
                focused: parent.focused
                open: root.dropOpen && parent.focused
                highlight: root.dropIndex
                cell: root.cell
                gap: root.gap
                windowSize: root.menuWindow
            }

            EntryList {
                id: textEditor
                visible: index === 0 || index === root.argumentsField
                anchors.fill: parent
                label: root.configFields[index]
                value: root.fieldValue(index)
                focused: parent.focused
                editing: root.editingText && index === root.configIndex && parent.focused
                capitalization: Font.AllUppercase
                prompts: [
                    { input: "cross", label: "OPEN KEYPAD" }
                ]
                cell: root.cell
                gap: root.gap
                onEditingChanged: {
                    if (!editing)
                        return
                    root.textFace = function(face) { textEditor.pressFace(face) }
                    root.textEdit = function(action) { textEditor.edit(action) }
                    root.textCircle = function() { textEditor.takeCircle() }
                }
                onEditFinished: function (text) {
                    if (index === 0 || index === root.argumentsField)
                        steam.setGameText(root.gameIndex, root.textColumn(index), text)
                }
                onDismissed: root.editingText = false
            }

            SettingsList {
                visible: index === root.deleteField
                anchors.fill: parent
                label: root.confirmingDelete && parent.focused ? "CONFIRM DELETE" : root.configFields[index]
                actionLabel: root.confirmingDelete ? "DELETE" : "DELETE GAME"
                focused: parent.focused
                cell: root.cell
                gap: root.gap
            }
        }
    }

    List {
        visible: root.pageIndex === 1
        x: 0
        y: root.listY
        width: root.listWidth
        height: parent.height - root.listY
        clip: true
        count: root.configFields.length
        currentIndex: root.configIndex
        cell: root.cell
        gap: root.gap
        focusHeight: root.configListFocusHeight
        delegate: configRow
    }

    DualSenseKeymap {
        z: 2
        x: 0
        y: parent.height - root.cell + (root.cell - height) / 2
        input: "circle"
        label: "SAVE & EXIT CONFIG"
        color: "white"
        cell: root.cell
        gap: root.gap
    }
}
