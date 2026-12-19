pragma Singleton
import QtQuick

QtObject {
    readonly property string pad: controller.pad

    function glyph(kind, input) {
        if (controller.keyboard)
            return keyboard(input)
        switch (kind) {
        case "dualsense":
            return dualsense(input)
        default:
            return dualsense(input)
        }
    }

    function keyboard(input) {
        const glyph = {
            "cross": "\uFF2C",
            "circle": "\uFF30",
            "square": "\uFF2B",
            "triangle": "\uFF2F",
            "up": "\uFF37",
            "down": "\uFF33",
            "left": "\uFF21",
            "right": "\uFF24",
            "dpad": "\u2423",
            "stick": "\u2423",
            "enter": "\u242E"
        }
        return glyph[input] || ""
    }

    function dualsense(input) {
        const glyph = {
            "cross": "\u21E3",
            "circle": "\u21E2",
            "square": "\u21E0",
            "triangle": "\u21E1",
            "up": "\u219F",
            "down": "\u21A1",
            "left": "\u219E",
            "right": "\u21A0",
            "dpad": "\u21CE",
            "l1": "\u21B0",
            "r1": "\u21B1",
            "l2": "\u21B2",
            "r2": "\u21B3",
            "options": "\u2208",
            "share": "\u2206",
            "stick": "\u21F1",
            "touchpad": "\u2207",
            "enter": "\u242E"
        }
        return glyph[input] || ""
    }
}
