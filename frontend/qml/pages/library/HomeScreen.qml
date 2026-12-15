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
    readonly property int outOfBoundsEdgeX: Math.round(gridBox.x)
    readonly property int outOfBoundsEdgeY: Math.round(gridBox.y)
    readonly property bool onFront: page === "gameFront" || page === "gameConfig"
    readonly property bool inLibrary: page === "libraryList" || onFront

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
            if (next[i] === "libraryList" || next[i] === "gameFront" || next[i] === "gameConfig")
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

    function showConfig() {
        if (!browse.onGame)
            return
        config.open()
        showLibrary("gameConfig")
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

    Item {
        id: gridBox
        x: devGrid.x + (devGrid.width - devGrid.boardWidth) / 2
        y: devGrid.y + (devGrid.height - devGrid.boardHeight) / 2
        width: devGrid.boardWidth
        height: devGrid.boardHeight
        z: 1
        clip: true
    }

    QtObject {
        id: localBoard
        property int x: 0
        property int y: 0
        property int cell: devGrid.cell
        property int gap: devGrid.gap
        property int width: gridBox.width
        property int boardWidth: gridBox.width
        property int slotsAcross: devGrid.slotsAcross
        property int slotsDown: devGrid.slotsDown

        function cellOrigin(column, row) {
            return Qt.point((column + 1) * (cell + gap), row * (cell + gap))
        }
    }

    BrowseView {
        id: browse
        board: localBoard
    }

    BackgroundImage {
        anchors.fill: parent
        z: -2
        focusedIndex: browse.focusedIndex
        focusX: {
            if (root.page === "setup")
                return gridBox.x + setupCard.x + setup.focusCenterX
            if (root.page === "search")
                return gridBox.x + searchCard.x + search.focusCenterX
            if (root.inLibrary)
                return gridBox.x + radialCard.x + radialCard.width / 2
            return listCard.x + browse.cardWidth / 2
        }
        focusY: {
            if (root.page === "setup")
                return gridBox.y + setupCard.y + setup.focusCenterY
            if (root.page === "search")
                return gridBox.y + searchCard.y + search.focusCenterY
            if (root.inLibrary)
                return gridBox.y + radialCard.y + radialCard.height / 2
            return listCard.y + browse.focusedOffset + browse.focusHeight / 2
        }
        focusRadius: Math.max(browse.cardWidth, browse.focusHeight) * 0.7
        cell: devGrid.cell
        gap: devGrid.gap
    }

    DevGrid {
        id: devGrid
        anchors.fill: parent
        anchors.margins: Config.margin
        visible: Config.devMode
        z: 0
    }

    LibraryCard {
        id: radialCard
        parent: root.contentItem
        edge: "left"
        revealed: root.inLibrary
        z: 0
        width: browse.spotDiameter
        height: browse.spotDiameter
        homeX: gridBox.x + browse.spotX - (root.onFront ? 5 * browse.column : 0) - width / 2
        homeY: gridBox.y + browse.spotY - height / 2
        RadialCard {
            anchors.fill: parent
        }
    }

    LibraryStage {
        id: stage
        parent: gridBox
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: root.page === "gameConfig" ? Math.max(0, configCard.homeX - gridBox.x) : parent.width
        z: 1

        Behavior on width {
            NumberAnimation {
                duration: Config.animationDuration
                easing.type: Easing.InOutCubic
            }
        }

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
            homeX: browse.logoX - (root.onFront ? 5 * browse.column : 0)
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
                board: localBoard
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
                board: localBoard
            }
        }

    }

    LibraryCard {
        id: configCard
        parent: root.contentItem
        edge: "right"
        revealed: root.page === "gameConfig"
        readonly property int span: root.outOfBoundsEdgeX + Config.listWidth + Config.cardEdge
        homeX: parent.width - span
        homeY: 0
        width: span
        height: root.height
        zOrder: 3
        GameConfigCard {
            id: config
            anchors.fill: parent
            gameIndex: browse.focusedIndex
            cell: devGrid.cell
            gap: devGrid.gap
            leftPadding: root.outOfBoundsEdgeX
            topPadding: root.outOfBoundsEdgeY
            bottomPadding: root.outOfBoundsEdgeY
            rightPadding: Config.cardEdge
            shown: configCard.revealed
        }
    }

    Item {
        id: leftPromptDock
        parent: gridBox
        y: browse.promptY
        height: devGrid.cell
        width: Math.max(stackPrompt.width, cyclePrompt.width + Config.gap + frontPrompt.width)
        readonly property int listSpan: browse.listX + browse.cardWidth + Config.gap
        x: root.page === "libraryList" ? listSpan : 0
        z: 2

        Behavior on x {
            NumberAnimation {
                duration: Config.animationDuration
                easing.type: Easing.InOutCubic
            }
        }
    }

    LibraryCard {
        id: leftPromptBlock
        parent: leftPromptDock
        edge: "left"
        revealed: root.inLibrary
        homeX: 0
        homeY: 0
        width: parent.width
        height: parent.height
        zOrder: 2
        clip: true

        LibraryCard {
            edge: "left"
            revealed: root.page === "libraryList"
            homeX: 0
            homeY: (leftPromptBlock.height - cyclePrompt.height) / 2
            width: cyclePrompt.width
            height: cyclePrompt.height
            DualSenseKeymap {
                id: cyclePrompt
                input: "down"
                label: "CYCLE GAMES"
                color: "white"
                cell: devGrid.cell
                gap: devGrid.gap
            }
        }

        LibraryCard {
            edge: "left"
            revealed: root.page === "libraryList"
            homeX: cyclePrompt.width + Config.gap
            homeY: (leftPromptBlock.height - frontPrompt.height) / 2
            width: frontPrompt.width
            height: frontPrompt.height
            DualSenseKeymap {
                id: frontPrompt
                input: "left"
                label: "GAME FRONT"
                color: "white"
                cell: devGrid.cell
                gap: devGrid.gap
            }
        }

        LibraryCard {
            edge: "left"
            revealed: root.page === "gameFront"
            homeX: 0
            homeY: (leftPromptBlock.height - stackPrompt.height) / 2
            width: stackPrompt.width
            height: stackPrompt.height
            DualSenseKeymap {
                id: stackPrompt
                input: "left"
                label: "GAME STACK"
                color: "white"
                cell: devGrid.cell
                gap: devGrid.gap
            }
        }
    }

    LibraryCard {
        id: rightPromptBlock
        parent: gridBox
        edge: "right"
        revealed: root.inLibrary
        readonly property int promptWidth: Math.max(configurePrompt.width, exitPrompt.width, addPrompt.width)
        homeX: stage.width - width
        homeY: browse.promptY
        width: promptWidth
        height: devGrid.cell
        zOrder: 2
        clip: true

        LibraryCard {
            edge: "right"
            revealed: root.page === "gameFront" && browse.onGame
            homeX: rightPromptBlock.width - width
            homeY: (rightPromptBlock.height - configurePrompt.height) / 2
            width: configurePrompt.width
            height: configurePrompt.height
            DualSenseKeymap {
                id: configurePrompt
                input: "right"
                label: "CONFIGURE GAME"
                color: "white"
                cell: devGrid.cell
                gap: devGrid.gap
            }
        }

        LibraryCard {
            edge: "right"
            revealed: root.page === "gameConfig"
            homeX: rightPromptBlock.width - width
            homeY: (rightPromptBlock.height - exitPrompt.height) / 2
            width: exitPrompt.width
            height: exitPrompt.height
            DualSenseKeymap {
                id: exitPrompt
                input: "left"
                label: "EXIT WITHOUT SAVE"
                color: config.itemChanging ? Config.colorInactive : "white"
                cell: devGrid.cell
                gap: devGrid.gap
            }
        }

        LibraryCard {
            edge: "right"
            revealed: !browse.onGame
            homeX: rightPromptBlock.width - width
            homeY: (rightPromptBlock.height - addPrompt.height) / 2
            width: addPrompt.width
            height: addPrompt.height
            DualSenseKeymap {
                id: addPrompt
                input: "cross"
                label: "SIMPLE ADD GAME"
                color: "white"
                cell: devGrid.cell
                gap: devGrid.gap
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
            if (root.page === "search") {
                search.face("square")
                return
            }
            if (root.page === "setup") {
                if (setup.editing) {
                    setup.pressFace("square")
                    return
                }
                setup.pickFile()
                return
            }
            if (root.page === "gameConfig") {
                if (config.typing) {
                    config.pressFace("square")
                    return
                }
                config.pickExecutable()
                return
            }
            if (root.inLibrary)
                browse.square()
        }
        function onCircle() {
            if (root.page === "search") {
                search.face("circle")
                return
            }
            if (root.page === "setup") {
                if (setup.editing) {
                    setup.pressFace("circle")
                    return
                }
                var unpacking = setup.mode === "unpack"
                root.pop()
                if (!unpacking && root.has("search"))
                    search.release()
                return
            }
            if (root.page === "gameConfig") {
                if (config.typing) {
                    config.pressFace("circle")
                    return
                }
                if (config.cancelChange() || config.cancelDrop())
                    return
                root.showFront()
                return
            }
            if (root.page === "search")
                root.pop()
        }
        function onCircleHeld() {
            if (root.inLibrary)
                browse.circleHeld()
        }
        function onTriangle() {
            if (root.page === "search") {
                search.face("triangle")
                return
            }
            if (root.page === "setup") {
                if (setup.editing) {
                    setup.pressFace("triangle")
                    return
                }
                setup.beginEdit()
                return
            }
            if (root.page === "gameConfig" && config.typing) {
                config.pressFace("triangle")
                return
            }
            if (root.page === "gameConfig" && (config.pastePath() || config.dropOpen))
                return
            if (root.inLibrary)
                browse.triangle()
        }
        function onCross() {
            if (root.page === "setup") {
                if (setup.editing) {
                    setup.pressFace("cross")
                    return
                }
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
            if (root.page === "gameConfig") {
                if (config.typing) {
                    config.pressFace("cross")
                    return
                }
                if (config.editPath() || config.editText() || config.changeDrop())
                    return
                config.activate()
                return
            }
            if (root.page === "search") {
                search.face("cross")
                return
            }
            if (root.inLibrary)
                browse.cross()
        }
        function onDown() {
            if (root.page === "setup") {
                if (setup.editing)
                    setup.edit("down")
                else
                    setup.moveFocus(1)
            } else if (root.page === "search")
                search.edit("down")
            else if (root.page === "gameConfig") {
                if (config.typing)
                    config.edit("down")
                else
                    config.moveItem(1)
            } else if (root.page === "libraryList")
                browse.move(1)
        }
        function onUp() {
            if (root.page === "setup") {
                if (setup.editing)
                    setup.edit("up")
                else
                    setup.moveFocus(-1)
            } else if (root.page === "search")
                search.edit("up")
            else if (root.page === "gameConfig") {
                if (config.typing)
                    config.edit("up")
                else
                    config.moveItem(-1)
            } else if (root.page === "libraryList")
                browse.move(-1)
        }
        function onLeft() {
            if (root.page === "search") {
                search.edit("left")
                return
            }
            if (root.page === "setup") {
                if (setup.editing)
                    setup.edit("left")
                return
            }
            if (root.page === "gameConfig") {
                if (config.typing) {
                    config.edit("left")
                    return
                }
                if (config.changing)
                    config.moveImage(-1)
                else if (!config.itemChanging)
                    root.showFront()
                return
            }
            if (root.page === "gameFront")
                root.showList()
            else if (root.page === "libraryList")
                root.showFront()
        }
        function onL1() {
            if (root.page === "gameConfig" && !config.typing)
                config.cyclePage(-1)
        }
        function onR1() {
            if (root.page === "search") {
                search.edit("backspace")
                return
            }
            if (root.page === "setup" && setup.editing) {
                setup.edit("backspace")
                return
            }
            if (root.page === "gameConfig") {
                if (config.typing)
                    config.edit("backspace")
                else
                    config.cyclePage(1)
            }
        }
        function onR2() {
            if (root.page === "search") {
                search.edit("paste")
                return
            }
            if (root.page === "setup" && setup.editing) {
                setup.edit("paste")
                return
            }
            if (root.page === "gameConfig" && config.typing)
                config.edit("paste")
        }
        function onRight() {
            if (root.page === "search") {
                search.edit("right")
                return
            }
            if (root.page === "setup") {
                if (setup.editing)
                    setup.edit("right")
                return
            }
            if (root.page === "gameConfig") {
                if (config.typing)
                    config.edit("right")
                else
                    config.moveImage(1)
            } else if (root.page === "libraryList")
                root.showFront()
            else if (root.page === "gameFront")
                root.showConfig()
        }
    }
}
