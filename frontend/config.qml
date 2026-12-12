pragma Singleton
import QtQuick

QtObject {
    readonly property int grid_size: 50
    readonly property int grid_font: 10
    readonly property string font: "Geist Mono"
    readonly property int fontsize: 14
    readonly property bool dev_grid: true

    
    readonly property color color_background: "#090909"
    readonly property color color_surface: "#242424"
    readonly property color color_inactive: "#DBDBDB"
    readonly property color color_active: "#FFE54F"
    
    readonly property int icon_size: 42
    readonly property int padding: 3
    readonly property int margin: 8
    readonly property int border: 4
    readonly property real blur: 1
    readonly property real card_blur: 1
    readonly property int animation_duration: 400
    readonly property int animation_delay: 500
}
