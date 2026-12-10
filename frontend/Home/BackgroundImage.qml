import QtQuick

Item {
    id: root
    required property int focusedIndex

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

    onFocusedIndexChanged: {
        if (bannerFade.running) {
            bannerFade.stop()
            fadeBanner.opacity = 0
            fadeBanner.armed = false
        }
        bannerDelay.restart()
    }

    Component.onCompleted: baseBanner.source = steam.banner(focusedIndex)
}
