import QtQuick

Item {
    id: root

    property string digit: ""
    property string letters: ""
    property bool highlighted: false
    property int cell: Config.gridSize
    property int gap: 1
    property int fontSize: Config.fontSize
    property bool inList: false

    readonly property int keySize: 2 * cell + gap

    implicitWidth: keySize
    implicitHeight: keySize
    width: implicitWidth
    height: implicitHeight

    readonly property color ink: {
        if (inList)
            return highlighted ? Config.colorActive : Config.colorBackground
        return highlighted ? Config.colorActive : Config.colorPrimary
    }

    Rectangle {
        anchors.fill: parent
        color: root.inList && !root.highlighted ? Config.colorActive : Config.colorBackground
        border.width: 2
        border.color: root.ink

        Column {
            anchors.centerIn: parent
            spacing: Config.padding
            width: parent.width - (2 + Config.padding) * 2

            Text {
                width: parent.width
                text: root.digit
                color: root.ink
                horizontalAlignment: Text.AlignHCenter
                font.family: Config.font
                font.pixelSize: root.fontSize
                font.bold: true
            }

            Text {
                width: parent.width
                text: root.letters.replace(/ /g, "␣")
                color: root.ink
                horizontalAlignment: Text.AlignHCenter
                font.family: Config.font
                font.pixelSize: root.fontSize
                font.bold: false
            }
        }
    }
}
