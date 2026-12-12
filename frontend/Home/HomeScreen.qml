import QtQuick
import QtQuick.Dialogs
import QtQuick.Effects

Window {
    id: root
    width: 1100
    height: 720
    visible: true
    title: "Caldera"
    color: "black"
    property int logoTick: 0
    property int progressTick: 0

    onActiveChanged: controller.active = active
    Component.onCompleted: controller.active = active

    Connections {
        target: steam
        function onLogoChanged(index) {
            if (index === gameList.focusedIndex)
                root.logoTick++
        }
    }

    BackgroundImage {
        anchors.fill: parent
        z: -2
        focusedIndex: gameList.focusedIndex
        focusX: setup.visible ? setup.focusCenterX : settings.visible ? settings.focusCenterX : search.visible ? search.focusCenterX : gameList.x + gameList.cardWidth / 2
        focusY: setup.visible ? setup.focusCenterY : settings.visible ? settings.focusCenterY : search.visible ? search.focusCenterY : gameList.y + gameList.focusedOffset + gameList.focusHeight / 2
        focusRadius: settings.visible ? Math.max(settings.focusWidth, settings.focusHeight) * 0.7 : Math.max(gameList.cardWidth, gameList.focusHeight) * 0.7
        cell: devGrid.cell
        gap: devGrid.gap
    }

    DevGrid {
        id: devGrid
        anchors.fill: parent
        anchors.margins: Config.margin
        visible: Config.dev_grid
        z: 0
    }

    VerticalGameList {
        id: gameList
        z: 1
        visible: !settings.visible && !search.visible && !setup.visible
        x: devGrid.x + devGrid.cellOrigin(0, 1).x
        y: {
            var bottom = logoDock.y + logoDock.height
            if (statusBlock.visible)
                bottom -= statusBlock.height + devGrid.cell + devGrid.gap
            return bottom - focusedOffset - focusHeight
        }
        count: steam.count
        cell: devGrid.cell
        gap: devGrid.gap
    }

    Item {
        id: logoDock
        z: 1
        visible: !settings.visible && !search.visible && !setup.visible
        anchors.left: gameList.right
        anchors.leftMargin: devGrid.cell + 2 * devGrid.gap
        anchors.top: parent.top
        anchors.bottom: promptBar.top
        anchors.bottomMargin: devGrid.cell + devGrid.gap
        width: 10 * devGrid.cell + 9 * devGrid.gap

        Column {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            spacing: devGrid.cell + devGrid.gap

            Item {
                id: logoFrame
                width: parent.width
                height: 5 * devGrid.cell + 4 * devGrid.gap
                clip: true

                readonly property int innerWidth: width - Config.padding * 2
                readonly property int innerHeight: height - Config.padding * 2
                readonly property bool hasLogo: gameList.focusedIndex < steam.count && gameLogo.source !== ""

                Image {
                    id: gameLogo
                    anchors.left: parent.left
                    anchors.bottom: parent.bottom
                    anchors.leftMargin: Config.padding
                    anchors.bottomMargin: Config.padding
                    width: {
                        if (!logoFrame.hasLogo || sourceSize.width <= 0 || sourceSize.height <= 0)
                            return 0
                        var scale = Math.min(logoFrame.innerWidth / sourceSize.width, logoFrame.innerHeight / sourceSize.height)
                        return Math.max(1, Math.round(sourceSize.width * scale))
                    }
                    height: {
                        if (!logoFrame.hasLogo || sourceSize.width <= 0 || sourceSize.height <= 0)
                            return 0
                        var scale = Math.min(logoFrame.innerWidth / sourceSize.width, logoFrame.innerHeight / sourceSize.height)
                        return Math.max(1, Math.round(sourceSize.height * scale))
                    }
                    visible: false
                    layer.enabled: true
                    source: {
                        root.logoTick
                        return gameList.focusedIndex < steam.count ? steam.logo(gameList.focusedIndex) : ""
                    }
                    fillMode: Image.PreserveAspectFit
                    horizontalAlignment: Image.AlignLeft
                    verticalAlignment: Image.AlignBottom
                    asynchronous: true
                }

                MultiEffect {
                    x: gameLogo.x
                    y: gameLogo.y
                    width: gameLogo.width
                    height: gameLogo.height
                    visible: gameLogo.width > 0 && gameLogo.height > 0
                    source: gameLogo
                    autoPaddingEnabled: true
                    shadowEnabled: true
                    shadowBlur: Config.blur
                    shadowOpacity: 0.85
                    shadowVerticalOffset: 14
                    shadowColor: "black"
                }
            }

            StatusBlock {
                id: statusBlock
                width: parent.width
                cell: devGrid.cell
                gap: devGrid.gap
                ready: keyPrompts.onGame && !keyPrompts.needsUnpack
                missing: keyPrompts.needsUnpack && !unpacking
                playing: keyPrompts.playing
                unpacking: {
                    root.progressTick
                    return steam.unpackActive(gameList.focusedIndex)
                }
                progress: {
                    root.progressTick
                    const value = steam.unpackProgress(gameList.focusedIndex)
                    return value < 0 ? 0 : Math.min(1, value)
                }
            }
        }
    }

    Item {
        id: promptBar
        z: 1
        visible: !settings.visible && !search.visible && !setup.visible
        anchors.left: parent.left
        anchors.right: parent.right
        height: devGrid.cell
        y: devGrid.y + devGrid.cellOrigin(0, devGrid.slotsDown - 1).y

        Row {
            id: keyPrompts
            anchors.right: parent.right
            anchors.rightMargin: Math.max(0, (promptBar.width - devGrid.boardWidth) / 2)
            anchors.verticalCenter: parent.verticalCenter
            spacing: devGrid.gap

            readonly property bool onGame: gameList.focusedIndex < steam.count
            readonly property bool needsUnpack: {
                steam.count
                root.progressTick
                return onGame && steam.appid(gameList.focusedIndex) <= 0 && !steam.hasExecutable(gameList.focusedIndex)
            }
            readonly property bool playing: {
                root.progressTick
                return onGame && steam.running(gameList.focusedIndex)
            }

            DualSenseKeymap {
                visible: keyPrompts.onGame && !keyPrompts.needsUnpack
                input: "square"
                label: "EDIT"
            }
            DualSenseKeymap {
                visible: !keyPrompts.onGame
                input: "cross"
                label: "SIMPLE ADD GAME"
            }
        }
    }

    Timer {
        id: unpackTick
        interval: 1000
        repeat: true
        running: true
        onTriggered: root.progressTick++
    }

    SearchGame {
        id: search
        anchors.fill: parent
        z: 2
        visible: false
        cell: devGrid.cell
        gap: devGrid.gap
        board: devGrid
    }

    SetupGame {
        id: setup
        anchors.fill: parent
        z: 3
        visible: false
        cell: devGrid.cell
        gap: devGrid.gap
        board: devGrid
    }

    GameSettings {
        id: settings
        anchors.fill: parent
        z: 2
        visible: false
        gameIndex: gameList.focusedIndex
        cell: devGrid.cell
        gap: devGrid.gap
        board: devGrid
    }

    Timer {
        interval: 2000
        repeat: true
        running: true
        onTriggered: steam.finishInstalls()
    }

    FileDialog {
        id: exeDialog
        title: "Choose an executable"
        fileMode: FileDialog.OpenFile
        onAccepted: steam.setExecutable(gameList.focusedIndex, setup.localPath(selectedFile))
    }

    Connections {
        target: controller
        function onSquare() {
            if (setup.visible) {
                setup.pickFile()
                return
            }
            if (search.visible || settings.visible)
                return
            if (keyPrompts.needsUnpack) {
                exeDialog.open()
                return
            }
            if (gameList.focusedIndex < steam.count)
                settings.open()
        }
        function onCircle() {
            if (setup.visible) {
                if (setup.editing)
                    setup.stopEdit()
                else {
                    var unpacking = setup.mode === "unpack"
                    setup.close()
                    if (!unpacking)
                        search.release()
                }
                return
            }
            if (search.visible)
                search.close()
            else if (settings.visible)
                settings.close()
        }
        function onCircleHeld() {
            if (setup.visible || search.visible || settings.visible)
                return
            if (gameList.focusedIndex < steam.count)
                steam.stop(gameList.focusedIndex)
        }
        function onTriangle() {
            if (setup.visible) {
                setup.beginEdit()
                return
            }
            if (search.visible || settings.visible)
                return
            if (keyPrompts.needsUnpack)
                setup.openUnpack(steam.name(gameList.focusedIndex))
        }
        function onCross() {
            if (setup.visible) {
                if (!setup.activate())
                    return
                if (setup.mode === "unpack") {
                    steam.unpackSetup(gameList.focusedIndex, setup.setupPath, setup.protonName(), setup.unpackPath)
                    setup.close()
                    return
                }
                var added = steam.addManual(setup.gameName, setup.executablePath, setup.protonName(), setup.arguments, setup.igdbId)
                if (added < 0)
                    return
                setup.close()
                search.close()
                gameList.focusedIndex = added
                return
            }
            if (settings.visible)
                settings.selectImage()
            else if (search.visible) {
                if (igdb.count > 0) {
                    setup.open(igdb.title(igdb.focusedIndex), igdb.gameId(igdb.focusedIndex))
                    search.hold()
                }
            } else if (gameList.focusedIndex < steam.count) {
                if (!keyPrompts.needsUnpack)
                    steam.play(gameList.focusedIndex)
            } else
                search.open()
        }
        function onDown() {
            if (setup.visible)
                setup.moveFocus(1)
            else if (search.visible)
                search.moveFocus(1)
            else if (settings.visible)
                settings.moveItem(1)
            else
                gameList.moveFocus(1)
        }
        function onUp() {
            if (setup.visible)
                setup.moveFocus(-1)
            else if (search.visible)
                search.moveFocus(-1)
            else if (settings.visible)
                settings.moveItem(-1)
            else
                gameList.moveFocus(-1)
        }
        function onLeft() {
            if (settings.visible)
                settings.moveImage(-1)
        }
        function onRight() {
            if (settings.visible)
                settings.moveImage(1)
        }
    }
}
