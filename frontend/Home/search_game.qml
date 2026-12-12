import QtQuick

Item {
    id: root
    required property int cell
    required property int gap
    required property var board

    readonly property int columns: 12
    readonly property int rows: Math.min(19, igdb.count === 0 ? 4 : 7 + igdb.count)
    readonly property int panelWidth: columns * cell + (columns - 1) * gap
    readonly property int panelHeight: rows * cell + (rows - 1) * gap
    readonly property int panelPad: cell + gap
    readonly property int centerBandWidth: 4 * cell + 3 * gap
    readonly property int centerBandX: (panelWidth - centerBandWidth) / 2
    readonly property int innerWidth: panelWidth - panelPad * 2
    readonly property int panelLeft: board.x + board.cellOrigin(columnFor((width - panelWidth) / 2), 0).x
    readonly property int panelTop: board.y + board.cellOrigin(0, 2).y
    readonly property real focusCenterX: panelLeft + panelWidth / 2
    readonly property real focusCenterY: panelTop + panelHeight / 2

    function columnFor(windowX) {
        var pitch = board.cell + board.gap
        if (pitch <= 0)
            return 0
        var originX = (board.width - board.boardWidth) / 2
        var column = Math.floor((windowX - board.x - originX) / pitch + 1e-6) - 1
        return column < 0 ? 0 : column
    }

    property bool held: false

    function open() {
        held = false
        queryField.text = ""
        visible = true
        queryField.forceActiveFocus()
        igdb.search("")
    }

    function close() {
        visible = false
        held = false
        queryField.focus = false
    }

    function hold() {
        held = true
        queryField.focus = false
    }

    function release() {
        held = false
        queryField.forceActiveFocus()
    }

    function moveFocus(delta) {
        igdb.moveFocus(delta)
    }

    Rectangle {
        id: panel
        visible: !root.held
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
            text: "SEARCH GAME"
            color: "white"
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            font.family: Config.font
            font.pixelSize: Config.fontsize
            font.bold: true
        }

        Rectangle {
            x: header.x + (header.width - header.contentWidth) / 2
            y: header.y + header.height - 2
            width: header.contentWidth
            height: 2
            color: Config.color_active
        }

        Item {
            id: searchBar
            x: root.panelPad
            y: header.y + header.height + root.gap
            width: root.innerWidth
            height: root.cell

            Text {
                anchors.fill: parent
                anchors.leftMargin: Config.padding
                anchors.rightMargin: Config.padding
                visible: queryField.text.length === 0
                text: "SEARCH"
                color: "#8a8a8a"
                verticalAlignment: Text.AlignVCenter
                font.family: Config.font
                font.pixelSize: Config.fontsize
                font.bold: false
            }

            TextInput {
                id: queryField
                anchors.fill: parent
                anchors.leftMargin: Config.padding
                anchors.rightMargin: Config.padding
                color: "white"
                clip: true
                verticalAlignment: TextInput.AlignVCenter
                font.family: Config.font
                font.pixelSize: Config.fontsize
                font.bold: false
                maximumLength: 80
                selectByMouse: true
                onTextChanged: searchDelay.restart()
                Keys.onDownPressed: function (event) {
                    root.moveFocus(1)
                    event.accepted = true
                }
                Keys.onUpPressed: function (event) {
                    root.moveFocus(-1)
                    event.accepted = true
                }
            }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: "white"
            }
        }

        Timer {
            id: searchDelay
            interval: 300
            onTriggered: igdb.search(queryField.text)
        }

        Item {
            id: results
            x: root.panelPad
            y: searchBar.y + searchBar.height + root.gap
            width: root.innerWidth
            height: panel.height - y - root.panelPad
            clip: true

            Repeater {
                model: igdb.count

                Item {
                    id: row
                    required property int index
                    readonly property bool focused: index === igdb.focusedIndex
                    readonly property int pitch: root.cell + root.gap
                    readonly property int focusHeight: 4 * root.cell + 3 * root.gap
                    readonly property int posterWidth: 3 * root.cell + 2 * root.gap
                    width: results.width
                    height: focused ? focusHeight : root.cell
                    y: {
                        igdb.count
                        igdb.focusedIndex
                        const focus = igdb.focusedIndex
                        const normalBefore = index - (focus < index ? 1 : 0)
                        const focusedBefore = focus < index ? 1 : 0
                        return normalBefore * pitch + focusedBefore * (focusHeight + root.gap)
                    }

                    Rectangle {
                        anchors.fill: parent
                        color: row.focused ? Config.color_active : "transparent"
                    }
                    opacity: {
                        const steps = Math.abs(index - igdb.focusedIndex)
                        const maxSteps = igdb.count - 1
                        return maxSteps > 0 ? 1 - steps / maxSteps : 1
                    }

                    Rectangle {
                        visible: row.focused
                        width: row.posterWidth
                        height: parent.height
                        color: "transparent"
                        clip: true

                        Image {
                            anchors.fill: parent
                            anchors.margins: Config.padding
                            source: {
                                igdb.count
                                igdb.posterRevision
                                return row.focused ? igdb.poster(index) : ""
                            }
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                        }
                    }

                    Item {
                        visible: row.focused
                        x: row.posterWidth + Config.margin
                        width: parent.width - x
                        height: parent.height

                        Column {
                            width: parent.width - Config.padding * 2
                            x: Config.padding
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: Config.margin

                            Text {
                                width: parent.width
                                text: {
                                    igdb.count
                                    return igdb.title(index)
                                }
                                color: "black"
                                wrapMode: Text.Wrap
                                maximumLineCount: 2
                                elide: Text.ElideRight
                                font.family: Config.font
                                font.pixelSize: Config.fontsize * 3
                                font.bold: true
                                font.capitalization: Font.AllUppercase
                            }

                            Text {
                                width: parent.width
                                visible: text.length > 0
                                text: {
                                    igdb.count
                                    var year = igdb.year(index)
                                    var studio = igdb.studio(index)
                                    if (year > 0 && studio.length > 0)
                                        return "IN " + year + " BY " + studio
                                    if (year > 0)
                                        return "IN " + year
                                    if (studio.length > 0)
                                        return "BY " + studio
                                    return ""
                                }
                                color: "black"
                                wrapMode: Text.Wrap
                                maximumLineCount: 2
                                elide: Text.ElideRight
                                font.family: Config.font
                                font.pixelSize: Config.fontsize
                                font.capitalization: Font.AllUppercase
                            }

                            DualSenseKeymap {
                                input: "cross"
                                label: "SELECT"
                                color: "black"
                                cell: root.cell
                                gap: root.gap
                            }
                        }
                    }

                    Text {
                        visible: !row.focused
                        anchors.fill: parent
                        anchors.leftMargin: Config.padding
                        anchors.rightMargin: Config.padding
                        text: {
                            igdb.count
                            return igdb.title(index)
                        }
                        color: "white"
                        verticalAlignment: Text.AlignVCenter
                        wrapMode: Text.NoWrap
                        elide: Text.ElideRight
                        font.family: Config.font
                        font.pixelSize: Config.fontsize
                        font.capitalization: Font.AllUppercase
                    }
                }
            }
        }
    }
}
