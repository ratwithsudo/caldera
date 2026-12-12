import QtQuick

Item {
    id: root

    property bool revealed: false
    property bool travel: false
    property bool glide: false
    property string edge: "left"
    property real homeX: 0
    property real homeY: 0
    property int zOrder: 1

    z: zOrder

    function parkX() {
        if (edge === "right")
            return (parent ? parent.width : 0) + Config.margin
        if (edge === "left")
            return -width - Config.margin
        return homeX
    }

    function parkY() {
        if (edge === "up")
            return -height - Config.margin
        if (edge === "down")
            return (parent ? parent.height : 0) + Config.margin
        return homeY
    }

    function layout(instant) {
        if (instant)
            travel = false
        x = revealed ? homeX : parkX()
        y = revealed ? homeY : parkY()
        if (instant)
            travel = true
    }

    Behavior on x {
        enabled: root.travel
        NumberAnimation {
            duration: Config.animationDuration
            easing.type: Easing.InOutCubic
        }
    }

    Behavior on y {
        enabled: root.travel
        NumberAnimation {
            duration: Config.animationDuration
            easing.type: Easing.InOutCubic
        }
    }

    onRevealedChanged: layout(false)
    onHomeXChanged: {
        var instant = !glide
        glide = false
        layout(instant)
    }
    onHomeYChanged: layout(true)
    onWidthChanged: if (!revealed) layout(true)
    onHeightChanged: if (!revealed && (edge === "up" || edge === "down")) layout(true)
    Component.onCompleted: layout(true)
}
