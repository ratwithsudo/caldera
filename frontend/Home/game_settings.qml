import QtQuick
import QtQuick.Dialogs
import QtQuick.Effects

Item {
    id: root
    required property int gameIndex
    required property int cell
    required property int gap
    required property var board

    property int itemIndex: 0
    readonly property int itemCount: 3
    property int revision: 0
    property int backgroundFocus: 0
    property int posterFocus: 0
    property int logoFocus: 0
    readonly property int imageIndex: itemIndex === 0 ? backgroundFocus : itemIndex === 1 ? posterFocus : logoFocus
    readonly property var itemNames: ["BACKGROUND IMAGE", "POSTER", "LOGO"]

    readonly property int columns: 12
    readonly property int rows: 20
    readonly property int panelWidth: columns * cell + (columns - 1) * gap
    readonly property int panelPad: cell + gap
    readonly property int focusWidth: 4 * cell + 3 * gap
    readonly property int focusHeight: 3 * cell + 2 * gap
    readonly property int posterWidth: 4 * cell + 3 * gap
    readonly property int posterHeight: 5 * cell + 4 * gap
    readonly property int restWidth: cell
    readonly property int centerBandWidth: focusWidth
    readonly property int centerBandX: (panelWidth - centerBandWidth) / 2

    function stripHeightFor(index) {
        return index === 1 ? posterHeight : focusHeight
    }

    function cardWidthFor(index) {
        return index === 1 ? posterWidth : focusWidth
    }

    function blockHeight(index) {
        return cell + gap + stripHeightFor(index) + gap + cell
    }

    readonly property int panelHeight: rows * cell + (rows - 1) * gap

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

    function columnFor(windowX) {
        var pitch = board.cell + board.gap
        if (pitch <= 0)
            return 0
        var originX = (board.width - board.boardWidth) / 2
        var column = Math.floor((windowX - board.x - originX) / pitch + 1e-6) - 1
        return column < 0 ? 0 : column
    }

    function rowFor(windowY) {
        var pitch = board.cell + board.gap
        if (pitch <= 0)
            return 0
        var originY = (board.height - board.boardHeight) / 2
        var row = Math.floor((windowY - board.y - originY) / pitch + 1e-6)
        return row < 0 ? 0 : row
    }

    function sectionTop(index) {
        let y = panelPad + cell + gap
        for (let i = 0; i < index; ++i)
            y += blockHeight(i) + gap
        return y
    }

    readonly property int panelLeft: board.x + board.cellOrigin(columnFor((width - panelWidth) / 2), 0).x
    readonly property int panelTop: board.y + board.cellOrigin(0, rowFor((height - panelHeight) / 2)).y
    readonly property real focusCenterX: panelLeft + panelWidth / 2
    readonly property real focusCenterY: panelTop + sectionTop(itemIndex) + cell + gap + stripHeightFor(itemIndex) / 2

    function open() {
        itemIndex = 0
        backgroundFocus = savedIndex(0)
        posterFocus = savedIndex(1)
        logoFocus = savedIndex(2)
        visible = true
    }

    function close() {
        visible = false
    }

    function selectImage() {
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

    function moveItem(delta) {
        if (itemCount < 1)
            return
        itemIndex = (itemIndex + (delta % itemCount) + itemCount) % itemCount
    }

    function moveImage(delta) {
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
        onAccepted: root.importPicked(selectedFile)
    }

    Rectangle {
        id: panel
        x: root.panelLeft
        y: root.panelTop
        width: root.panelWidth
        height: root.panelHeight
        color: "black"

        Text {
            id: tabLabel
            x: root.centerBandX
            y: root.panelPad
            width: root.centerBandWidth
            height: root.cell
            text: "APPEARANCES"
            color: "white"
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            font.family: Config.font
            font.pixelSize: Config.fontsize
            font.bold: true
        }

        Rectangle {
            x: tabLabel.x + (tabLabel.width - tabLabel.contentWidth) / 2
            y: tabLabel.y + tabLabel.height - 2
            width: tabLabel.contentWidth
            height: 2
            color: Config.color_active
        }

        Repeater {
            model: root.itemCount

            Item {
                id: section
                required property int index
                readonly property bool active: index === root.itemIndex
                readonly property int pictures: root.countFor(index)
                readonly property int chosen: root.focusFor(index)
                readonly property int slots: pictures + 1
                readonly property int stripHeight: root.stripHeightFor(index)
                readonly property int chosenWidth: root.cardWidthFor(index)
                readonly property int stripWidth: {
                    let width = 0
                    for (let i = 0; i < slots; ++i) {
                        width += (i === chosen ? chosenWidth : root.restWidth)
                        if (i + 1 < slots)
                            width += root.gap
                    }
                    return width
                }

                x: root.panelPad
                y: root.sectionTop(index)
                width: parent.width - root.panelPad * 2
                height: root.blockHeight(index)

                Text {
                    id: rowLabel
                    x: root.centerBandX - section.x
                    width: root.centerBandWidth
                    height: root.cell
                    text: root.itemNames[section.index]
                    color: section.active ? Config.color_active : "white"
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    font.family: Config.font
                    font.pixelSize: Config.fontsize
                    font.bold: false
                }

                Item {
                    id: viewport
                    y: root.cell + root.gap - Config.border
                    width: parent.width
                    height: section.stripHeight + Config.border * 2
                    clip: true

                    Item {
                        y: Config.border
                        width: section.stripWidth
                        height: section.stripHeight
                        x: (viewport.width - section.chosenWidth) / 2 - section.chosen * (root.restWidth + root.gap)

                        Repeater {
                            model: section.slots

                            Item {
                                id: slot
                                required property int index
                                readonly property bool adding: index === section.pictures
                                readonly property bool focused: section.active && index === section.chosen

                                x: {
                                    const focus = section.chosen
                                    let pos = 0
                                    for (let i = 0; i < index; ++i)
                                        pos += (i === focus ? section.chosenWidth : root.restWidth) + root.gap
                                    return pos
                                }
                                z: focused ? 1 : 0
                                opacity: {
                                    const steps = Math.abs(index - section.chosen)
                                    const maxSteps = section.slots - 1
                                    return maxSteps > 0 ? 1 - steps / maxSteps : 1
                                }
                                width: index === section.chosen ? section.chosenWidth : root.restWidth
                                height: section.stripHeight

                                Item {
                                    id: cardFace
                                    anchors.fill: parent
                                    anchors.margins: Config.padding
                                    visible: false
                                    layer.enabled: true

                                    Rectangle {
                                        anchors.fill: parent
                                        color: "black"
                                    }

                                    Image {
                                        anchors.fill: parent
                                        visible: !slot.adding
                                        source: slot.adding ? "" : root.urlFor(section.index, index)
                                        fillMode: Image.PreserveAspectCrop
                                        asynchronous: true
                                    }
                                }

                                MultiEffect {
                                    x: cardFace.x
                                    y: cardFace.y
                                    width: cardFace.width
                                    height: cardFace.height
                                    source: cardFace
                                    autoPaddingEnabled: true
                                    shadowEnabled: true
                                    shadowBlur: Config.card_blur
                                    shadowOpacity: 0.9
                                    shadowVerticalOffset: 14
                                    shadowColor: "black"
                                }

                                Item {
                                    anchors.centerIn: parent
                                    visible: slot.adding && slot.width > root.restWidth
                                    z: 1
                                    width: crossIcon.width + Config.padding + addLabel.width
                                    height: Math.max(crossIcon.height, addLabel.height)

                                    Image {
                                        id: crossIcon
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: Config.fontsize
                                        height: Config.fontsize
                                        source: "qrc:/images/cross.png"
                                        fillMode: Image.PreserveAspectFit
                                    }

                                    Text {
                                        id: addLabel
                                        anchors.verticalCenter: parent.verticalCenter
                                        anchors.left: crossIcon.right
                                        anchors.leftMargin: Config.padding
                                        text: "ADD IMAGE"
                                        color: "white"
                                        font.family: Config.font
                                        font.pixelSize: Config.fontsize
                                        font.bold: false
                                    }
                                }

                                Image {
                                    anchors.centerIn: parent
                                    visible: slot.adding && slot.width <= root.restWidth
                                    z: 1
                                    width: Config.fontsize
                                    height: Config.fontsize
                                    source: "qrc:/images/cross.png"
                                    fillMode: Image.PreserveAspectFit
                                }

                                Rectangle {
                                    visible: slot.focused
                                    z: 2
                                    x: -Config.border
                                    y: -Config.border
                                    width: parent.width + Config.border * 2
                                    height: parent.height + Config.border * 2
                                    color: "transparent"
                                    border.width: Config.border
                                    border.color: Config.color_active
                                }
                            }
                        }
                    }
                }

                Text {
                    x: root.centerBandX - section.x
                    y: root.cell + root.gap + section.stripHeight + root.gap
                    width: root.centerBandWidth
                    height: root.cell
                    text: root.resolutionFor(section.index)
                    color: "white"
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    font.family: Config.font
                    font.pixelSize: Config.fontsize
                    font.bold: false
                }
            }
        }
    }
}
