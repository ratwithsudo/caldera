import QtQuick

QtObject {
    id: root

    required property var board
    property int focusedIndex: 0

    readonly property int count: steam.count
    readonly property int entryCount: count + 1
    readonly property bool onGame: focusedIndex < count
    readonly property bool needsUnpack: onGame && steam.appid(focusedIndex) <= 0 && !steam.hasExecutable(focusedIndex)

    readonly property int cardWidth: 4 * board.cell + 3 * board.gap
    readonly property int focusHeight: 5 * board.cell + 4 * board.gap
    readonly property int restHeight: board.cell
    readonly property int focusedOffset: focusedIndex * (restHeight + board.gap)

    readonly property int promptY: board.y + board.cellOrigin(0, board.slotsDown - 1).y
    readonly property int dockBottom: promptY - board.cell - board.gap
    readonly property int statusHeight: 2 * board.cell + board.gap
    readonly property int focusBottom: dockBottom - (onGame ? statusHeight + board.cell + board.gap : 0)
    readonly property int listX: board.x + board.cellOrigin(0, 1).x
    readonly property int listY: focusBottom - focusedOffset - focusHeight

    readonly property int column: board.cell + board.gap
    readonly property real spotDiameter: 2 * (15 * board.cell + 14 * board.gap)
    readonly property real spotX: listX + cardWidth / 2
    readonly property real spotY: listY + focusedOffset + focusHeight / 2
    readonly property int logoX: listX + 5 * column
    readonly property int logoWidth: 10 * board.cell + 9 * board.gap
    readonly property int logoHeight: 5 * board.cell + 4 * board.gap
    readonly property int logoY: focusBottom - logoHeight
    readonly property int statusY: logoY + logoHeight + board.cell + board.gap

    signal play(int index)
    signal add()
    signal edit()
    signal unpack(string name)
    signal pickExe()
    signal stop(int index)

    function cardHeight(index) {
        return index === focusedIndex ? focusHeight : restHeight
    }

    function cardY(index) {
        var pos = 0
        for (var i = 0; i < index; ++i)
            pos += cardHeight(i) + board.gap
        return listY + pos
    }

    function cardOpacity(index) {
        var steps = Math.abs(index - focusedIndex)
        var maxSteps = entryCount - 1
        return maxSteps > 0 ? 1 - steps / maxSteps : 1
    }

    function move(delta) {
        if (entryCount < 1)
            return
        focusedIndex = (focusedIndex + (delta % entryCount) + entryCount) % entryCount
    }

    function cross() {
        if (!onGame) {
            add()
            return
        }
        if (!needsUnpack)
            play(focusedIndex)
    }

    function square() {
        if (!onGame)
            return
        if (needsUnpack)
            pickExe()
        else
            edit()
    }

    function triangle() {
        if (needsUnpack)
            unpack(steam.name(focusedIndex))
    }

    function circleHeld() {
        if (onGame)
            stop(focusedIndex)
    }

    onCountChanged: {
        if (focusedIndex > count)
            focusedIndex = count
    }
}
