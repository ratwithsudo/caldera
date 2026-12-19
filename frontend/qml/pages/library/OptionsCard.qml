import QtQuick
import QtQuick.Controls

Pane {
    id: root

    required property int cell
    required property int gap
    property bool shown: true
    padding: 0

    property int itemIndex: 0
    readonly property int itemCount: 2
    readonly property bool onSettings: itemIndex === 1
    signal openSettings()

    function open() {
        itemIndex = 0
    }

    function moveItem(delta) {
        itemIndex = Math.max(0, Math.min(itemCount - 1, itemIndex + delta))
    }

    function activate() {
        if (onSettings)
            openSettings()
    }

    onShownChanged: {
        if (shown)
            open()
    }

    background: Rectangle {
        color: "black"
    }

    contentItem: Item {
        id: body
        implicitHeight: content.implicitHeight

        Column {
            id: content
            width: parent.width
            spacing: Config.blockInset

            Item {
                width: parent.width
                height: title.height

                Text {
                    id: title
                    anchors.left: parent.left
                    anchors.bottom: parent.bottom
                    text: "CALDERA"
                    color: Config.colorPrimary
                    font.family: Config.font
                    font.pixelSize: Config.fontSize * 2
                    font.bold: true
                    font.capitalization: Font.AllUppercase
                }

                Text {
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: Math.round((Config.fontSize * 2 - Config.fontSize) / 4)
                    text: Config.version
                    color: Config.colorInactive
                    font.family: Config.font
                    font.pixelSize: Config.fontSize
                }
            }

            Row {
                spacing: Config.blockInset

                Rectangle {
                    id: power
                    width: 8 * root.cell + 7 * root.gap
                    height: 2 * root.cell + root.gap
                    color: Config.colorSurface
                    clip: true

                    readonly property bool focused: root.shown && root.itemIndex === 0
                    readonly property real level: Math.max(0, Math.min(1, controller.battery))
                    readonly property color ink: level > 0.55 ? Config.colorBackground : Config.colorActive

                    Rectangle {
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: parent.width * power.level
                        color: Config.colorActive

                        Behavior on width {
                            NumberAnimation { duration: Config.animationDuration }
                        }
                    }

                    Item {
                        anchors.fill: parent
                        anchors.margins: Config.blockPadding

                        Text {
                            anchors.left: parent.left
                            anchors.top: parent.top
                            text: "POWER"
                            color: power.level > 0.55 ? Config.colorBackground : Config.colorInactive
                            font.family: Config.font
                            font.pixelSize: Config.fontSize
                            font.capitalization: Font.AllUppercase
                        }

                        Text {
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            text: Math.round(power.level * 100) + "%"
                            color: power.ink
                            font.family: Config.font
                            font.pixelSize: Config.fontSize * 2
                            font.bold: true
                        }
                    }

                    Rectangle {
                        visible: power.focused
                        anchors.fill: parent
                        color: "transparent"
                        border.width: Config.border
                        border.color: Config.colorPrimary
                    }
                }

                Rectangle {
                    id: settings
                    width: 8 * root.cell + 7 * root.gap
                    height: 2 * root.cell + root.gap
                    color: focused ? Config.colorActive : Config.colorSurface
                    clip: true

                    readonly property bool focused: root.shown && root.itemIndex === 1

                    Item {
                        anchors.fill: parent
                        anchors.margins: Config.blockPadding

                        Text {
                            anchors.left: parent.left
                            anchors.top: parent.top
                            text: "SETTINGS"
                            color: settings.focused ? Config.colorBackground : Config.colorInactive
                            font.family: Config.font
                            font.pixelSize: Config.fontSize
                            font.capitalization: Font.AllUppercase
                        }

                        DualSenseKeymap {
                            visible: settings.focused
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            input: "cross"
                            label: "OPEN"
                            color: Config.colorBackground
                            cell: root.cell
                            gap: root.gap
                        }
                    }
                }
            }
        }
    }
}
