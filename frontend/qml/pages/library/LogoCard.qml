import QtQuick
import QtQuick.Effects

Item {
    id: root

    property int gameIndex: 0
    property int logoTick: 0

    readonly property int innerWidth: width - Config.padding * 2
    readonly property int innerHeight: height - Config.padding * 2
    readonly property bool hasLogo: gameIndex < steam.count && gameLogo.source !== ""

    clip: true

    Image {
        id: gameLogo
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.leftMargin: Config.padding
        anchors.bottomMargin: Config.padding
        width: {
            if (!root.hasLogo || sourceSize.width <= 0 || sourceSize.height <= 0)
                return 0
            var scale = Math.min(root.innerWidth / sourceSize.width, root.innerHeight / sourceSize.height)
            return Math.max(1, Math.round(sourceSize.width * scale))
        }
        height: {
            if (!root.hasLogo || sourceSize.width <= 0 || sourceSize.height <= 0)
                return 0
            var scale = Math.min(root.innerWidth / sourceSize.width, root.innerHeight / sourceSize.height)
            return Math.max(1, Math.round(sourceSize.height * scale))
        }
        visible: false
        layer.enabled: true
        source: {
            root.logoTick
            return root.gameIndex < steam.count ? steam.logo(root.gameIndex) : ""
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
