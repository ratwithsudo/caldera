import QtQuick

Rectangle {
    id: root

    property int cell: Config.grid_size
    property int gap: 1
    property bool ready: false
    property bool unpacking: false
    property bool missing: false
    property bool playing: false
    property real progress: 0

    readonly property bool armed: ready && !unpacking && !missing
    readonly property color ink: armed || (unpacking && progress > 0.55) ? Config.color_background : Config.color_active
    readonly property int statusSize: Config.fontsize * 2

    width: 10 * cell + 9 * gap
    height: 2 * cell + gap
    visible: ready || unpacking || missing
    color: armed ? Config.color_active : Config.color_surface
    clip: true

    Rectangle {
        visible: root.unpacking
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: parent.width * Math.max(0, Math.min(1, root.progress))
        color: Config.color_active

        Behavior on width {
            NumberAnimation { duration: Config.animation_duration }
        }
    }

    Item {
        anchors.fill: parent
        anchors.margins: Config.margin

        Text {
            id: caption
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.right: prompts.left
            anchors.rightMargin: Config.margin
            anchors.topMargin: Config.padding
            text: root.missing ? "EXECUTABLE FILE NOT FOUND!" : (root.unpacking ? "UNPACKING" : "READY")
            color: root.armed ? Config.color_background : (root.ink === Config.color_background ? Config.color_background : Config.color_inactive)
            font.family: Config.font
            font.pixelSize: Config.fontsize
            font.capitalization: Font.AllUppercase
            elide: Text.ElideRight
        }

        Text {
            visible: root.unpacking
            anchors.left: parent.left
            anchors.right: prompts.left
            anchors.rightMargin: Config.margin
            anchors.top: caption.bottom
            anchors.topMargin: Config.margin
            anchors.bottom: parent.bottom
            text: (Math.max(0, Math.min(1, root.progress)) * 100).toFixed(2) + "%"
            color: root.ink
            font.family: Config.font
            font.pixelSize: root.statusSize
            font.bold: true
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }

        Row {
            id: prompts
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            spacing: Config.margin

            DualSenseKeymap {
                visible: root.armed
                input: "cross"
                label: "PLAY"
                color: Config.color_background
            }
            DualSenseKeymap {
                visible: root.playing && !root.unpacking && !root.missing
                input: "circle"
                label: "HOLD QUIT"
                color: root.armed ? Config.color_background : Config.color_inactive
            }
            DualSenseKeymap {
                visible: root.missing && !root.unpacking
                input: "triangle"
                label: "UNPACK"
                color: Config.color_inactive
            }
            DualSenseKeymap {
                visible: root.missing && !root.unpacking
                input: "square"
                label: "SELECT EXE"
                color: Config.color_inactive
            }
        }
    }
}
