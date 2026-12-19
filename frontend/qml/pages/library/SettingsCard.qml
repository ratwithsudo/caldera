import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs

Pane {
    id: root

    required property int cell
    required property int gap
    property bool shown: true
    padding: 0

    property int pageIndex: 0
    property int itemIndex: 0
    property bool editingEntry: false
    property bool dropOpen: false
    property int dropIndex: 0
    property var textFace: function(face) {}
    property var textEdit: function(action) {}
    property var textCircle: function() {}
    readonly property var pageNames: ["DISPLAY", "DEFAULTS", "BETA"]
    readonly property var pageItems: [
        ["FULLSCREEN", "GRID SIZE", "FONT SIZE", "ANIMATION DURATION", "ANIMATION DELAY"],
        Config.windows ? ["GAME FOLDER"] : ["GAME FOLDER", "PROTON"],
        ["DEV GRID", "CLIENT ID", "CLIENT SECRET"]
    ]
    readonly property var protonList: {
        var names = []
        var count = proton.count
        for (var i = 0; i < count; ++i)
            names.push(proton.name(i))
        return names
    }
    readonly property var protonChoices: {
        var names = ["LATEST"]
        for (var i = 0; i < protonList.length; ++i)
            names.push(protonList[i])
        return names
    }
    readonly property string shownProton: {
        if (appSettings.proton.length > 0 && proton.indexOf(appSettings.proton) >= 0)
            return appSettings.proton
        var name = proton.latest()
        return name.length > 0 ? "LATEST (" + name + ")" : "LATEST"
    }
    readonly property var currentItems: pageItems[pageIndex]
    readonly property int itemCount: currentItems.length

    readonly property int headerHeight: cell
    readonly property int listY: 2 * (cell + gap)
    readonly property int listWidth: 20 * cell + 19 * gap
    readonly property bool onFolder: pageIndex === 1 && itemIndex === 0
    readonly property bool onIgdb: pageIndex === 2 && itemIndex >= 1
    readonly property bool onEntry: onFolder || onIgdb
    readonly property int padHeight: Config.keypadBlock(cell, gap)
    readonly property int menuWindow: 5
    readonly property int dropRowHeight: {
        var shown = Math.min(menuWindow, protonChoices.length)
        if (!dropOpen || shown < 1)
            return 2 * cell + gap
        return 2 * cell + gap + gap + shown * cell + (shown - 1) * gap
    }
    readonly property int rowFocusHeight: editingEntry ? (2 * cell + gap + cell + padHeight)
                                         : (dropOpen ? dropRowHeight : (2 * cell + gap))
    readonly property int pitch: cell + gap
    readonly property int listX: {
        var raw = (availableWidth - listWidth) / 2
        if (raw <= 0)
            return 0
        return Math.ceil(raw / pitch) * pitch
    }
    readonly property real focusCenterX: leftPadding + listX + listWidth / 2
    readonly property real focusCenterY: topPadding + listY + itemIndex * (cell + gap) + rowFocusHeight / 2

    function open() {
        pageIndex = 0
        itemIndex = 0
        editingEntry = false
        dropOpen = false
        appSettings.beginEdit()
        proton.refresh()
    }

    function localPath(fileUrl) {
        var text = fileUrl.toString()
        if (text.indexOf("file://") === 0)
            return decodeURIComponent(text.slice(7))
        return text
    }

    function changeDrop() {
        if (pageIndex !== 1 || itemIndex !== 1 || editingEntry)
            return false
        if (protonChoices.length < 1)
            return true
        if (!dropOpen) {
            dropIndex = 0
            var current = appSettings.proton.length > 0 && proton.indexOf(appSettings.proton) >= 0
                    ? appSettings.proton : "LATEST"
            for (var i = 0; i < protonChoices.length; ++i) {
                if (protonChoices[i] === current) {
                    dropIndex = i
                    break
                }
            }
            dropOpen = true
            return true
        }
        appSettings.proton = dropIndex === 0 ? "" : protonChoices[dropIndex]
        dropOpen = false
        return true
    }

    function moveDrop(delta) {
        if (!dropOpen || protonChoices.length < 1)
            return false
        var next = dropIndex + delta
        if (next < 0 || next >= protonChoices.length)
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

    function saveAndExit() {
        appSettings.save()
    }

    function exitNoSave() {
        appSettings.discard()
    }

    function showPage(index) {
        editingEntry = false
        dropOpen = false
        pageIndex = index
        itemIndex = 0
    }

    function pressFace(face) {
        textFace(face)
    }

    function edit(action) {
        textEdit(action)
    }

    function takeCircle() {
        textCircle()
    }

    function chooseFolder() {
        if (!onFolder || editingEntry)
            return false
        if (appSettings.gameFolder.length > 0)
            folderDialog.currentFolder = "file://" + encodeURI(appSettings.gameFolder)
        folderDialog.open()
        return true
    }

    function pasteFolder() {
        if (!onEntry || editingEntry)
            return false
        var text = steam.clipboardText().trim()
        if (text.length > 0)
            setEntryValue(text)
        return true
    }

    function openKeypad() {
        if (!onEntry || editingEntry)
            return false
        editingEntry = true
        return true
    }

    function setEntryValue(text) {
        if (pageIndex === 2 && itemIndex === 1)
            appSettings.igdbClientId = text
        else if (pageIndex === 2 && itemIndex === 2)
            appSettings.igdbClientSecret = text
        else
            appSettings.gameFolder = text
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

    function moveItem(delta) {
        if (editingEntry || moveDrop(delta))
            return
        var next = itemIndex + delta
        if (next < 0 || next >= itemCount)
            return
        itemIndex = next
    }

    onShownChanged: {
        if (shown)
            open()
    }

    background: Rectangle {
        color: "black"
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
            x: (parent.width - width) / 2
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

    function activate() {
        if (editingEntry)
            return
        if (pageIndex === 0 && itemIndex === 0)
            appSettings.fullscreen = !appSettings.fullscreen
        else if (pageIndex === 2 && itemIndex === 0)
            appSettings.devGrid = !appSettings.devGrid
        else if (onEntry)
            openKeypad()
        else if (!Config.windows && pageIndex === 1 && itemIndex === 1)
            changeDrop()
    }

    function nudge(delta) {
        if (dropOpen)
            return
        if (pageIndex !== 0)
            return
        if (itemIndex === 1)
            appSettings.gridSize = appSettings.gridSize + delta
        else if (itemIndex === 2)
            appSettings.fontSize = appSettings.fontSize + delta
        else if (itemIndex === 3)
            appSettings.animationDuration = appSettings.animationDuration + delta * 10
        else if (itemIndex === 4)
            appSettings.animationDelay = appSettings.animationDelay + delta * 10
    }

    Component {
        id: settingsRow

        Item {
            property int index: 0
            property bool focused: false
            readonly property bool toggle: (root.pageIndex === 0 && index === 0) || (root.pageIndex === 2 && index === 0)
            readonly property bool slider: root.pageIndex === 0 && index >= 1
            readonly property bool entry: (root.pageIndex === 1 && index === 0) || (root.pageIndex === 2 && index >= 1)
            readonly property bool drop: !Config.windows && root.pageIndex === 1 && index === 1

            width: parent ? parent.width : root.listWidth
            height: parent ? parent.height : (focused ? root.rowFocusHeight : root.cell)

            SettingsList {
                anchors.fill: parent
                visible: !parent.toggle && !parent.slider && !parent.entry && !parent.drop
                label: root.currentItems[parent.index] || ""
                value: ""
                focused: parent.focused
                cell: root.cell
                gap: root.gap
            }

            EntryList {
                id: folderEntry
                anchors.fill: parent
                visible: parent.entry
                label: root.currentItems[parent.index] || ""
                value: root.pageIndex === 2 && parent.index === 1 ? appSettings.igdbClientId
                       : root.pageIndex === 2 && parent.index === 2 ? appSettings.igdbClientSecret
                       : appSettings.gameFolder
                focused: parent.focused
                editing: root.editingEntry && parent.focused
                secret: root.pageIndex === 2 && parent.index >= 1
                prompts: root.pageIndex === 2 && parent.index >= 1
                         ? [{ input: "triangle", label: "PASTE" }, { input: "cross", label: "OPEN KEYPAD" }]
                         : [{ input: "square", label: "CHOOSE DIRECTORY" }, { input: "triangle", label: "PASTE" }, { input: "cross", label: "OPEN KEYPAD" }]
                cell: root.cell
                gap: root.gap
                onEditingChanged: {
                    if (!editing)
                        return
                    root.textFace = function(face) { folderEntry.pressFace(face) }
                    root.textEdit = function(action) { folderEntry.edit(action) }
                    root.textCircle = function() { folderEntry.takeCircle() }
                }
                onEditFinished: function(text) { root.setEntryValue(text) }
                onDismissed: root.editingEntry = false
            }

            DropList {
                anchors.fill: parent
                visible: parent.drop
                label: "PROTON"
                value: root.shownProton
                options: root.protonChoices
                focused: parent.focused
                open: root.dropOpen && parent.focused
                highlight: root.dropIndex
                cell: root.cell
                gap: root.gap
                windowSize: root.menuWindow
            }

            ToggleList {
                anchors.fill: parent
                visible: parent.toggle
                label: root.currentItems[parent.index] || ""
                value: root.pageIndex === 2 ? appSettings.devGrid : appSettings.fullscreen
                focused: parent.focused
                cell: root.cell
                gap: root.gap
            }

            SliderList {
                anchors.fill: parent
                visible: parent.slider
                label: root.currentItems[parent.index] || ""
                value: parent.index === 1 ? appSettings.gridSize
                     : parent.index === 2 ? appSettings.fontSize
                     : parent.index === 3 ? appSettings.animationDuration
                     : appSettings.animationDelay
                from: parent.index === 1 ? 10 : parent.index === 2 ? 8 : 50
                to: parent.index === 1 ? 500 : parent.index === 2 ? 25 : 1000
                step: parent.index <= 2 ? 1 : 10
                focused: parent.focused
                cell: root.cell
                gap: root.gap
            }
        }
    }

    List {
        x: root.listX
        y: root.listY
        width: root.listWidth
        height: parent.height - root.listY
        clip: true
        count: root.itemCount
        currentIndex: root.itemIndex
        cell: root.cell
        gap: root.gap
        focusHeight: root.rowFocusHeight
        delegate: settingsRow
    }

    FolderDialog {
        id: folderDialog
        title: "Choose a game folder"
        onAccepted: appSettings.gameFolder = root.localPath(selectedFolder)
    }

    DualSenseKeymap {
        z: 2
        x: 0
        y: parent.height - root.cell + (root.cell - height) / 2
        visible: !root.onFolder && !root.editingEntry
        input: "square"
        label: "SAVE AND EXIT"
        color: "white"
        cell: root.cell
        gap: root.gap
    }

    DualSenseKeymap {
        z: 2
        x: parent.width - width
        y: parent.height - root.cell + (root.cell - height) / 2
        visible: !root.editingEntry && !root.dropOpen
        input: "circle"
        label: "EXIT WITH NO SAVE"
        color: "white"
        cell: root.cell
        gap: root.gap
    }
}
