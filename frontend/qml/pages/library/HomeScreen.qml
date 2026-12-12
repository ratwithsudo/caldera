import QtQuick
import QtQuick.Dialogs

Window {
    id: root

    width: 1100
    height: 720
    visible: true
    title: "Caldera"
    color: "black"

    property int logoTick: 0
    property int progressTick: 0
    property var stack: ["libraryList"]
    readonly property string page: stack[stack.length - 1]
    readonly property bool inLibrary: page === "libraryList" || page === "gameFront"

    function has(name) {
        return stack.indexOf(name) !== -1
    }

    function push(name) {
        var next = stack.slice()
        next.push(name)
        stack = next
        settle.restart()
    }

    function pop() {
        if (stack.length < 2)
            return
        stack = stack.slice(0, stack.length - 1)
        settle.restart()
    }

    function home() {
        stack = ["libraryList"]
        settle.restart()
    }

    function showLibrary(name) {
        var next = stack.slice()
        var at = -1
        for (var i = 0; i < next.length; ++i) {
            if (next[i] === "libraryList" || next[i] === "gameFront")
                at = i
        }
        if (at < 0)
            next.unshift(name)
        else
            next[at] = name
        stack = next
    }

    function showFront() {
        logoCard.glide = true
        statusCard.glide = true
        radialCard.glide = true
        showLibrary("gameFront")
    }

    function showList() {
        logoCard.glide = true
        statusCard.glide = true
        radialCard.glide = true
        showLibrary("libraryList")
    }

    function localPath(fileUrl) {
        var text = fileUrl.toString()
        if (text.indexOf("file://") === 0)
            return decodeURIComponent(text.slice(7))
        return text
    }

    onActiveChanged: controller.active = active
    Component.onCompleted: controller.active = active

    Connections {
        target: steam
        function onLogoChanged(index) {
            if (index === browse.focusedIndex)
                root.logoTick++
        }
    }

    BrowseView {
        id: browse
        board: devGrid
    }

    BackgroundImage {
        anchors.fill: parent
        z: -2
        focusedIndex: browse.focusedIndex
        focusX: {
            if (root.page === "setup")
                return setupCard.x + setup.focusCenterX
            if (root.page === "settings")
                return settingsCard.x + settings.focusCenterX
            if (root.page === "search")
                return searchCard.x + search.focusCenterX
            if (root.inLibrary)
                return radialCard.x + radialCard.width / 2
            return listCard.x + browse.cardWidth / 2
        }
        focusY: {
            if (root.page === "setup")
                return setupCard.y + setup.focusCenterY
            if (root.page === "settings")
                return settingsCard.y + settings.focusCenterY
            if (root.page === "search")
                return searchCard.y + search.focusCenterY
            if (root.inLibrary)
                return radialCard.y + radialCard.height / 2
            return listCard.y + browse.focusedOffset + browse.focusHeight / 2
        }
        focusRadius: root.page === "settings"
                     ? Math.max(settings.focusWidth, settings.focusHeight) * 0.7
                     : Math.max(browse.cardWidth, browse.focusHeight) * 0.7
        cell: devGrid.cell
        gap: devGrid.gap
    }

    Item {
        anchors.fill: parent
        z: -1
        clip: true

        LibraryCard {
            id: radialCard
            edge: "left"
            revealed: root.inLibrary
            width: browse.spotDiameter
            height: browse.spotDiameter
            homeX: browse.spotX - (root.page === "gameFront" ? 5 * browse.column : 0) - width / 2
            homeY: browse.spotY - height / 2
            RadialCard {
                anchors.fill: parent
            }
        }
    }

    DevGrid {
        id: devGrid
        anchors.fill: parent
        anchors.margins: Config.margin
        visible: Config.devGrid
        z: 0
    }

    LibraryStage {
        id: stage
        anchors.fill: parent
        z: 1

        LibraryCard {
            id: listCard
            edge: "left"
            revealed: root.page === "libraryList"
            homeX: browse.listX
            homeY: browse.listY
            width: browse.cardWidth
            height: gameList.contentHeight
            GameListCard {
                id: gameList
                anchors.fill: parent
                count: steam.count
                focusedIndex: browse.focusedIndex
                cell: devGrid.cell
                gap: devGrid.gap
            }
        }

        LibraryCard {
            id: logoCard
            edge: "left"
            revealed: root.inLibrary
            homeX: browse.logoX - (root.page === "gameFront" ? 5 * browse.column : 0)
            homeY: browse.logoY
            width: browse.logoWidth
            height: browse.logoHeight
            LogoCard {
                anchors.fill: parent
                gameIndex: browse.focusedIndex
                logoTick: root.logoTick
            }
        }

        LibraryCard {
            id: statusCard
            edge: "left"
            revealed: root.inLibrary && browse.onGame
            homeX: logoCard.homeX
            homeY: browse.statusY
            width: browse.logoWidth
            height: browse.statusHeight
            StatusBlock {
                anchors.fill: parent
                cell: devGrid.cell
                gap: devGrid.gap
                ready: browse.onGame && !browse.needsUnpack
                missing: browse.needsUnpack && !unpacking
                playing: {
                    root.progressTick
                    return browse.onGame && steam.running(browse.focusedIndex)
                }
                unpacking: {
                    root.progressTick
                    return browse.onGame && steam.unpackActive(browse.focusedIndex)
                }
                progress: {
                    root.progressTick
                    const value = steam.unpackProgress(browse.focusedIndex)
                    return value < 0 ? 0 : Math.min(1, value)
                }
            }
        }

        LibraryCard {
            id: searchCard
            edge: "right"
            revealed: root.has("search")
            homeX: 0
            homeY: 0
            width: stage.width
            height: stage.height
            zOrder: 3
            SearchGame {
                id: search
                anchors.fill: parent
                cell: devGrid.cell
                gap: devGrid.gap
                board: devGrid
            }
        }

        LibraryCard {
            id: setupCard
            edge: "right"
            revealed: root.page === "setup"
            homeX: 0
            homeY: 0
            width: stage.width
            height: stage.height
            zOrder: 4
            SetupGame {
                id: setup
                anchors.fill: parent
                cell: devGrid.cell
                gap: devGrid.gap
                board: devGrid
            }
        }

        LibraryCard {
            id: settingsCard
            edge: "right"
            revealed: root.page === "settings"
            homeX: 0
            homeY: 0
            width: stage.width
            height: stage.height
            zOrder: 3
            GameSettings {
                id: settings
                anchors.fill: parent
                gameIndex: browse.focusedIndex
                cell: devGrid.cell
                gap: devGrid.gap
                board: devGrid
            }
        }
    }

    Item {
        id: promptBar
        z: 2
        opacity: root.inLibrary ? 1 : 0
        anchors.left: parent.left
        anchors.right: parent.right
        height: devGrid.cell
        y: browse.promptY

        Behavior on opacity {
            NumberAnimation { duration: Config.animationDuration }
        }

        Row {
            anchors.right: parent.right
            anchors.rightMargin: Math.max(0, (promptBar.width - devGrid.boardWidth) / 2)
            anchors.verticalCenter: parent.verticalCenter
            spacing: devGrid.gap

            DualSenseKeymap {
                visible: browse.onGame && !browse.needsUnpack
                input: "square"
                label: "EDIT"
            }
            DualSenseKeymap {
                visible: !browse.onGame
                input: "cross"
                label: "SIMPLE ADD GAME"
            }
        }
    }

    Timer {
        interval: 1000
        repeat: true
        running: true
        onTriggered: root.progressTick++
    }

    Timer {
        interval: 2000
        repeat: true
        running: true
        onTriggered: steam.finishInstalls()
    }

    Timer {
        id: settle
        interval: Config.animationDuration
        onTriggered: {
            if (!root.has("search"))
                search.close()
            if (root.page !== "setup")
                setup.close()
            if (root.page !== "settings")
                settings.close()
        }
    }

    FileDialog {
        id: exeDialog
        title: "Choose an executable"
        fileMode: FileDialog.OpenFile
        onAccepted: steam.setExecutable(browse.focusedIndex, root.localPath(selectedFile))
    }

    Connections {
        target: browse
        function onPlay(index) { steam.play(index) }
        function onAdd() {
            search.open()
            root.push("search")
        }
        function onEdit() {
            settings.open()
            root.push("settings")
        }
        function onUnpack(name) {
            setup.openUnpack(name)
            root.push("setup")
        }
        function onPickExe() { exeDialog.open() }
        function onStop(index) { steam.stop(index) }
    }

    Connections {
        target: controller
        function onSquare() {
            if (root.page === "setup") {
                setup.pickFile()
                return
            }
            if (root.inLibrary)
                browse.square()
        }
        function onCircle() {
            if (root.page === "setup") {
                if (setup.editing) {
                    setup.stopEdit()
                    return
                }
                var unpacking = setup.mode === "unpack"
                root.pop()
                if (!unpacking && root.has("search"))
                    search.release()
                return
            }
            if (root.page === "search" || root.page === "settings")
                root.pop()
        }
        function onCircleHeld() {
            if (root.inLibrary)
                browse.circleHeld()
        }
        function onTriangle() {
            if (root.page === "setup") {
                setup.beginEdit()
                return
            }
            if (root.inLibrary)
                browse.triangle()
        }
        function onCross() {
            if (root.page === "setup") {
                if (!setup.activate())
                    return
                if (setup.mode === "unpack") {
                    steam.unpackSetup(browse.focusedIndex, setup.setupPath, setup.protonName(), setup.unpackPath)
                    root.pop()
                    return
                }
                var added = steam.addManual(setup.gameName, setup.executablePath, setup.protonName(), setup.arguments, setup.igdbId)
                if (added < 0)
                    return
                browse.focusedIndex = added
                root.home()
                return
            }
            if (root.page === "settings") {
                settings.selectImage()
                return
            }
            if (root.page === "search") {
                if (igdb.count < 1)
                    return
                search.hold()
                setup.open(igdb.title(igdb.focusedIndex), igdb.gameId(igdb.focusedIndex))
                root.push("setup")
                return
            }
            if (root.inLibrary)
                browse.cross()
        }
        function onDown() {
            if (root.page === "setup")
                setup.moveFocus(1)
            else if (root.page === "search")
                search.moveFocus(1)
            else if (root.page === "settings")
                settings.moveItem(1)
            else if (root.inLibrary)
                browse.move(1)
        }
        function onUp() {
            if (root.page === "setup")
                setup.moveFocus(-1)
            else if (root.page === "search")
                search.moveFocus(-1)
            else if (root.page === "settings")
                settings.moveItem(-1)
            else if (root.inLibrary)
                browse.move(-1)
        }
        function onLeft() {
            if (root.page === "settings")
                settings.moveImage(-1)
            else if (root.page === "gameFront")
                root.showList()
        }
        function onRight() {
            if (root.page === "settings")
                settings.moveImage(1)
            else if (root.page === "libraryList")
                root.showFront()
        }
    }
}
