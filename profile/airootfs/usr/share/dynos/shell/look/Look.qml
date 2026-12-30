import QtQuick
import "../dynoshell/components/theme/Glass.js" as Glass

// The colours and measures of the desktop, in light and dark.
QtObject {
    property bool dark: false
    property color accent: "#0a84ff"
    property bool solid: false            // high contrast, or a computer that cannot blur

    readonly property string font: "Inter"
    readonly property color text: dark ? "#f5f5f7" : "#1d1d1f"
    readonly property color quiet: dark ? Qt.rgba(0.92, 0.92, 0.96, 0.6) : Qt.rgba(0.24, 0.24, 0.26, 0.6)
    readonly property color line: dark ? Qt.rgba(1, 1, 1, 0.14) : Qt.rgba(0, 0, 0, 0.12)
    readonly property color hover: dark ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(0, 0, 0, 0.07)
    readonly property color card: dark ? Qt.rgba(1, 1, 1, 0.07) : Qt.rgba(1, 1, 1, 0.55)
    readonly property color red: "#ff3b30"

    // Glass: at least a quarter opaque, or the compositor takes it for a shadow and does not blur behind it.
    readonly property color dock: solid ? (dark ? "#2a2a2c" : "#ececee") : dark ? Qt.rgba(0.17, 0.17, 0.19, 0.42) : Qt.rgba(0.97, 0.97, 0.98, 0.38)
    readonly property color menu: solid ? (dark ? "#2a2a2c" : "#f6f6f7") : dark ? Qt.rgba(0.15, 0.15, 0.16, 0.72) : Qt.rgba(0.97, 0.97, 0.98, 0.72)
    readonly property var rim: Glass.rimOf(Glass.lookValues("regular"), { accent: "#ffffff" })
    readonly property var shade: ({ enabled: true, blur: 28, spread: 0, offsetX: 0, offsetY: 8, color: Qt.rgba(0, 0, 0, 0.22), glassColor: Qt.rgba(0, 0, 0, dark ? 0.24 : 0.16) })
}
