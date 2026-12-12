import QtQuick
import QtQuick.Effects

Item {
    id: root
    required property int focusedIndex
    property real focusX: width / 2
    property real focusY: height / 2
    property real focusRadius: 140
    property int cell: Config.grid_size
    property int gap: 1
    readonly property real darkenRadius: 15 * cell + 14 * gap

    Image {
        id: baseBanner
        anchors.fill: parent
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
    }

    Image {
        id: fadeBanner
        anchors.fill: parent
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        opacity: 0
        property bool armed: false

        function beginFade() {
            if (!armed) {
                return
            }
            armed = false
            opacity = 0
            bannerFade.restart()
        }

        onStatusChanged: {
            if (armed && status === Image.Ready) {
                beginFade()
            } else if (armed && status === Image.Error) {
                armed = false
            }
        }
    }

    Item {
        id: blurSource
        anchors.fill: parent
        visible: false
        layer.enabled: true

        Image {
            anchors.fill: parent
            source: baseBanner.source
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
        }

        Image {
            anchors.fill: parent
            source: fadeBanner.source
            fillMode: Image.PreserveAspectCrop
            opacity: fadeBanner.opacity
            asynchronous: true
        }
    }

    Canvas {
        id: blurMask
        anchors.fill: parent
        visible: false
        layer.enabled: true

        function repaint() {
            requestPaint()
        }

        onPaint: {
            var ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            var cx = root.focusX
            var cy = root.focusY
            var clear = Math.max(8, root.focusRadius * 0.75)
            var reach = clear * 3.2
            var gradient = ctx.createRadialGradient(cx, cy, clear * 0.55, cx, cy, reach)
            gradient.addColorStop(0.0, "white")
            gradient.addColorStop(0.18, "white")
            gradient.addColorStop(1.0, "black")
            ctx.fillStyle = gradient
            ctx.fillRect(0, 0, width, height)
        }

        onWidthChanged: repaint()
        onHeightChanged: repaint()
    }

    MultiEffect {
        anchors.fill: parent
        source: blurSource
        blurEnabled: true
        blur: 1
        blurMax: 48
        maskEnabled: true
        maskSource: blurMask
        maskInverted: true
    }

    Canvas {
        id: darkenMask
        anchors.fill: parent

        function repaint() {
            requestPaint()
        }

        onPaint: {
            var ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            var cx = root.focusX
            var cy = root.focusY
            var radius = Math.max(8, root.darkenRadius)
            var gradient = ctx.createRadialGradient(cx, cy, radius * 0.35, cx, cy, radius)
            gradient.addColorStop(0.0, "rgba(0,0,0,0.4)")
            gradient.addColorStop(1.0, "rgba(0,0,0,0)")
            ctx.fillStyle = gradient
            ctx.fillRect(0, 0, width, height)
        }

        onWidthChanged: repaint()
        onHeightChanged: repaint()
    }

    Timer {
        id: bannerDelay
        interval: Config.animation_delay
        onTriggered: {
            const next = steam.banner(root.focusedIndex)
            if (next.toString() === baseBanner.source.toString()) {
                return
            }
            fadeBanner.armed = true
            fadeBanner.source = next
            if (fadeBanner.status === Image.Ready) {
                fadeBanner.beginFade()
            }
        }
    }

    NumberAnimation {
        id: bannerFade
        target: fadeBanner
        property: "opacity"
        from: 0
        to: 1
        duration: Config.animation_duration
        onFinished: {
            baseBanner.source = fadeBanner.source
            fadeBanner.opacity = 0
            fadeBanner.armed = false
        }
    }

    function queueBanner() {
        if (bannerFade.running) {
            bannerFade.stop()
            fadeBanner.opacity = 0
            fadeBanner.armed = false
        }
        bannerDelay.restart()
    }

    onFocusedIndexChanged: queueBanner()

    Connections {
        target: steam
        function onBannerChanged(index) {
            if (index === root.focusedIndex) {
                root.queueBanner()
            }
        }
    }

    Component.onCompleted: baseBanner.source = steam.banner(focusedIndex)

    onFocusXChanged: {
        blurMask.repaint()
        darkenMask.repaint()
    }
    onFocusYChanged: {
        blurMask.repaint()
        darkenMask.repaint()
    }
    onFocusRadiusChanged: {
        blurMask.repaint()
        darkenMask.repaint()
    }
    onDarkenRadiusChanged: darkenMask.repaint()
}
