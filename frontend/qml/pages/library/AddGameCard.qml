import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs

Pane {
    id: root

    required property int cell
    required property int gap
    property bool shown: true
    padding: 0

    property string page: "search"
    property int itemIndex: 0
    property int setupIndex: 0
    property bool editingText: false
    property bool editingPath: false
    property bool dropOpen: false
    property int dropIndex: 0
    property int protonIndex: 0
    property string searchText: ""
    property string gameName: ""
    property string executablePath: ""
    property string arguments: ""
    property double igdbId: 0
    property int resultCount: 0
    property int resultTick: 0
    property int posterTick: 0
    property var textFace: function() {}
    property var textEdit: function() {}
    property var textCircle: function() {}
    readonly property bool onSetup: page === "setup"
    readonly property bool typing: editingText || editingPath
    readonly property bool itemChanging: typing || dropOpen
    readonly property int resultCap: 12
    readonly property int itemCount: onSetup ? setupFields.length : 1 + resultCount
    readonly property var setupFields: Config.windows
                                       ? ["GAME NAME", "EXE LOCATION", "ARGUMENTS", "CONFIRM"]
                                       : ["GAME NAME", "EXE LOCATION", "PROTON", "ARGUMENTS", "CONFIRM"]
    readonly property int protonField: Config.windows ? -1 : 2
    readonly property int argumentsField: Config.windows ? 2 : 3
    readonly property int confirmField: Config.windows ? 3 : 4
    readonly property var protonList: {
        var names = []
        var count = proton.count
        for (var i = 0; i < count; ++i)
            names.push(proton.name(i))
        return names
    }

    readonly property int headerHeight: cell
    readonly property int listY: 2 * (cell + gap)
    readonly property int searchRowHeight: 2 * cell + gap
    readonly property int gameRowHeight: 3 * cell + 2 * gap
    readonly property int posterWidth: 2 * cell + gap
    readonly property int pathRowHeight: 3 * cell + 2 * gap
    readonly property int keypadHeight: Config.keypadBlock(cell, gap)
    readonly property int editRowHeight: pathRowHeight + cell + keypadHeight
    readonly property int menuWindow: 5
    readonly property int dropRowHeight: {
        var shown = Math.min(menuWindow, protonList.length)
        if (!dropOpen || shown < 1)
            return pathRowHeight
        return pathRowHeight + gap + shown * cell + (shown - 1) * gap
    }
    readonly property int focusRowHeight: {
        if (onSetup) {
            if (setupIndex === protonField)
                return dropRowHeight
            if (typing)
                return editRowHeight
            if (setupIndex === confirmField)
                return 2 * cell + gap
            return pathRowHeight
        }
        if (itemIndex !== 0)
            return gameRowHeight
        return typing ? editRowHeight : searchRowHeight
    }
    readonly property real focusCenterX: leftPadding + availableWidth / 2
    readonly property real focusCenterY: topPadding + listY + (onSetup ? setupIndex : itemIndex) * (cell + gap) + focusRowHeight / 2

    function pressFace(face) {
        if (face === "circle")
            textCircle()
        else
            textFace(face)
    }

    function edit(action) {
        textEdit(action)
    }

    function resetModes() {
        editingText = false
        editingPath = false
        dropOpen = false
    }

    function open() {
        page = "search"
        itemIndex = 0
        setupIndex = 0
        protonIndex = 0
        resetModes()
        searchText = ""
        gameName = ""
        executablePath = ""
        arguments = ""
        igdbId = 0
        resultCount = 0
        steam.cancelArt()
        igdb.search("")
    }

    function openSetup() {
        var pick = selectedGame()
        if (!pick)
            return false
        proton.refresh()
        gameName = pick.name
        igdbId = pick.id
        if (pick.id > 0)
            steam.prefetchArt(pick.id)
        executablePath = ""
        arguments = ""
        setupIndex = 0
        protonIndex = 0
        var name = appSettings.proton
        if (name.length < 1 || proton.indexOf(name) < 0)
            name = proton.latest()
        var at = proton.indexOf(name)
        protonIndex = at >= 0 ? at : 0
        resetModes()
        page = "setup"
        return true
    }

    function backToSearch() {
        if (!onSetup)
            return false
        steam.cancelArt()
        resetModes()
        page = "search"
        return true
    }

    function editSearch() {
        if (onSetup || itemIndex !== 0)
            return false
        editingText = !editingText
        return true
    }

    function confirmSearch(text) {
        if (onSetup || itemIndex !== 0)
            return false
        if (typing) {
            pressFace("square")
            editingText = false
        }
        if (text !== undefined && text !== null)
            searchText = text
        itemIndex = 0
        igdb.search(searchText)
        return true
    }

    function fieldValue(index) {
        if (index === 0)
            return gameName
        if (index === 1)
            return executablePath
        if (index === protonField)
            return protonList.length > 0 ? protonList[Math.min(protonIndex, protonList.length - 1)] : ""
        if (index === argumentsField)
            return arguments
        return ""
    }

    function protonName() {
        if (Config.windows || protonList.length < 1)
            return ""
        return protonList[Math.min(protonIndex, protonList.length - 1)]
    }

    function editText() {
        if (!onSetup || (setupIndex !== 0 && setupIndex !== argumentsField))
            return false
        editingText = !editingText
        return true
    }

    function editPath() {
        if (!onSetup || setupIndex !== 1)
            return false
        editingPath = !editingPath
        return true
    }

    function pastePath() {
        if (!onSetup || setupIndex !== 1)
            return false
        var text = steam.clipboardText().trim()
        if (text.length === 0)
            return true
        executablePath = text
        editingPath = false
        return true
    }

    function pickExecutable() {
        if (!onSetup || setupIndex !== 1)
            return false
        fileDialog.open()
        return true
    }

    function changeDrop() {
        if (!onSetup || setupIndex !== protonField)
            return false
        if (protonList.length < 1)
            return true
        if (!dropOpen) {
            dropIndex = Math.min(protonIndex, protonList.length - 1)
            dropOpen = true
            return true
        }
        protonIndex = dropIndex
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

    function activate() {
        if (!onSetup || setupIndex !== confirmField)
            return false
        return gameName.trim().length > 0
    }

    function moveItem(delta) {
        if (typing || moveDrop(delta))
            return
        if (onSetup) {
            var nextSetup = setupIndex + delta
            if (nextSetup < 0 || nextSetup >= setupFields.length)
                return
            resetModes()
            setupIndex = nextSetup
            return
        }
        var next = itemIndex + delta
        if (next < 0 || next >= itemCount)
            return
        itemIndex = next
        if (itemIndex > 0) {
            var game = itemIndex - 1
            if (game !== igdb.focusedIndex)
                igdb.moveFocus(game - igdb.focusedIndex)
        }
    }

    function gameTitle(index) {
        const tick = resultTick
        return igdb.title(index)
    }

    function gameMeta(index) {
        const tick = resultTick
        var year = igdb.year(index)
        var studio = igdb.studio(index)
        if (studio.length > 0 && year > 0)
            return studio + " IN " + year
        if (studio.length > 0)
            return studio
        if (year > 0)
            return "IN " + year
        return ""
    }

    function gamePoster(index) {
        const tick = posterTick
        return igdb.poster(index)
    }

    function selectedGame() {
        if (itemIndex < 1 || itemIndex > resultCount)
            return null
        var game = itemIndex - 1
        return {
            name: igdb.title(game),
            id: igdb.gameId(game)
        }
    }

    Connections {
        target: igdb
        function onResultsChanged() {
            root.resultCount = Math.min(root.resultCap, igdb.count)
            root.resultTick++
            if (!root.onSetup && root.itemIndex >= root.itemCount)
                root.itemIndex = Math.max(0, root.itemCount - 1)
        }
        function onPosterRevisionChanged() {
            root.posterTick++
        }
    }

    FileDialog {
        id: fileDialog
        title: "Choose an executable"
        fileMode: FileDialog.OpenFile
        nameFilters: ["All files (*)"]
        onAccepted: {
            var path = selectedFile.toString()
            if (path.indexOf("file://") === 0)
                path = decodeURIComponent(path.slice(7))
            root.executablePath = path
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
            x: parent.width
            y: 0
            width: 4 * (root.cell + root.gap)
            height: parent.height
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "#40000000" }
                GradientStop { position: 0.5; color: "#1A000000" }
                GradientStop { position: 1.0; color: "#00000000" }
            }
        }
    }

    Item {
        x: 0
        y: 0
        width: parent.width
        height: root.headerHeight

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.verticalCenter: parent.verticalCenter
            text: "ADD NEW GAME"
            color: "white"
            font.family: Config.font
            font.pixelSize: Config.fontSize * 2
            font.bold: true
            font.capitalization: Font.AllUppercase
        }
    }

    Component {
        id: listRow

        Item {
            property int index: 0
            property bool focused: false
            readonly property bool searchItem: index === 0

            Text {
                visible: searchItem ? !focused : !focused
                anchors.fill: parent
                anchors.leftMargin: root.cell + root.gap
                anchors.rightMargin: Config.padding
                text: searchItem ? "SEARCH GAME" : root.gameTitle(index - 1)
                color: focused ? "black" : "white"
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
                font.family: Config.font
                font.pixelSize: Config.fontSize
                font.capitalization: Font.AllUppercase
            }

            TextList {
                id: searchEditor
                visible: searchItem && focused
                anchors.fill: parent
                label: "SEARCH GAME"
                value: root.searchText
                actionLabel: ""
                pinValue: true
                editing: root.editingText && searchItem
                cell: root.cell
                gap: root.gap
                rowHeight: root.searchRowHeight
                onEditingChanged: {
                    if (!editing)
                        return
                    root.textFace = function(face) { searchEditor.pressFace(face) }
                    root.textEdit = function(action) { searchEditor.edit(action) }
                    root.textCircle = function() { searchEditor.takeCircle() }
                }
                onEditFinished: function (text) {
                    root.searchText = text
                }
                onDismissed: root.editingText = false
            }

            Item {
                visible: !searchItem && focused
                anchors.fill: parent
                anchors.margins: Config.blockPadding

                Image {
                    id: poster
                    anchors.left: parent.left
                    anchors.bottom: parent.bottom
                    width: root.posterWidth
                    height: parent.height
                    source: root.gamePoster(index - 1)
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                }

                Column {
                    anchors.left: poster.right
                    anchors.leftMargin: Config.margin
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    spacing: Config.margin

                    Text {
                        width: parent.width
                        visible: text.length > 0
                        text: root.gameMeta(index - 1)
                        color: "black"
                        wrapMode: Text.NoWrap
                        elide: Text.ElideRight
                        font.family: Config.font
                        font.pixelSize: Config.fontSize
                        font.capitalization: Font.AllUppercase
                    }

                    Text {
                        width: parent.width
                        text: root.gameTitle(index - 1)
                        color: "black"
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                        font.family: Config.font
                        font.pixelSize: Config.fontSize * 2
                        font.bold: true
                        font.capitalization: Font.AllUppercase
                    }
                }
            }
        }
    }

    Component {
        id: setupRow

        Item {
            property int index: 0
            property bool focused: false

            Text {
                visible: !focused
                anchors.fill: parent
                anchors.leftMargin: root.cell + root.gap
                anchors.rightMargin: Config.padding
                text: root.setupFields[index]
                color: "white"
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
                font.family: Config.font
                font.pixelSize: Config.fontSize
                font.capitalization: Font.AllUppercase
            }

            PathList {
                id: pathEditor
                visible: focused && index === 1
                anchors.fill: parent
                label: root.setupFields[index]
                value: root.fieldValue(index)
                editing: root.editingPath && index === 1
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
                        root.executablePath = text
                }
                onDismissed: root.editingPath = false
            }

            DropList {
                visible: focused && index === root.protonField
                anchors.fill: parent
                label: root.setupFields[index]
                value: root.fieldValue(index)
                options: root.protonList
                open: root.dropOpen
                highlight: root.dropIndex
                cell: root.cell
                gap: root.gap
                windowSize: root.menuWindow
            }

            TextList {
                id: textEditor
                visible: focused && (index === 0 || index === root.argumentsField)
                anchors.fill: parent
                label: root.setupFields[index]
                value: root.fieldValue(index)
                editing: root.editingText && index === root.setupIndex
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
                    if (index === 0)
                        root.gameName = text
                    else if (index === root.argumentsField)
                        root.arguments = text
                }
                onDismissed: root.editingText = false
            }

            Item {
                visible: focused && index === root.confirmField
                anchors.fill: parent
                anchors.margins: Config.blockPadding

                Text {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    text: root.setupFields[index]
                    color: "black"
                    elide: Text.ElideRight
                    font.family: Config.font
                    font.pixelSize: Config.fontSize
                    font.capitalization: Font.AllUppercase
                }

                DualSenseKeymap {
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    input: "cross"
                    label: "CONFIRM"
                    color: "black"
                    cell: root.cell
                    gap: root.gap
                }
            }
        }
    }

    List {
        visible: !root.onSetup
        x: 0
        y: root.listY
        width: Config.listWidth
        height: parent.height - root.listY
        clip: true
        count: 1 + root.resultCount
        currentIndex: root.itemIndex
        cell: root.cell
        gap: root.gap
        focusHeight: root.onSetup ? root.gameRowHeight : root.focusRowHeight
        delegate: listRow
    }

    List {
        visible: root.onSetup
        x: 0
        y: root.listY
        width: Config.listWidth
        height: parent.height - root.listY
        clip: true
        count: root.setupFields.length
        currentIndex: root.setupIndex
        cell: root.cell
        gap: root.gap
        focusHeight: root.focusRowHeight
        delegate: setupRow
    }

    DualSenseKeymap {
        z: 2
        visible: !root.onSetup && root.itemIndex > 0 && !root.typing
        x: 0
        y: parent.height - root.cell + (root.cell - height) / 2
        input: "square"
        label: "ADD GAME"
        color: "white"
        cell: root.cell
        gap: root.gap
    }

    DualSenseKeymap {
        z: 2
        x: parent.width - width
        y: parent.height - root.cell + (root.cell - height) / 2
        input: "circle"
        label: root.onSetup ? "BACK" : "EXIT"
        color: "white"
        cell: root.cell
        gap: root.gap
    }
}
