import QtQuick

// The colours and measures of the desktop, in light and dark.
QtObject {
    property bool dark: false
    property color accent: "#0a84ff"
    property bool solid: false            // high contrast, or a computer that cannot blur

    // Its file calls itself one or the other. Without this Qt takes whatever font comes first.
    readonly property string font: ["Inter", "Inter Variable"].find(name => Qt.fontFamilies().includes(name)) || "sans-serif"
    readonly property color text: dark ? "#f5f5f7" : "#1d1d1f"
    readonly property color quiet: dark ? Qt.rgba(0.92, 0.92, 0.96, 0.6) : Qt.rgba(0.24, 0.24, 0.26, 0.6)
    readonly property color line: dark ? Qt.rgba(1, 1, 1, 0.14) : Qt.rgba(0, 0, 0, 0.12)
    readonly property color hover: dark ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(0, 0, 0, 0.07)
    readonly property color chosen: dark ? Qt.rgba(1, 1, 1, 0.17) : Qt.rgba(0, 0, 0, 0.1) // what is chosen where blue would be too loud: a place in a sidebar, a view in the bar
    readonly property color paper: dark ? "#1e1e20" : "#ffffff" // of windows: gtk/4.css
    readonly property color card: dark ? Qt.rgba(1, 1, 1, 0.07) : Qt.rgba(1, 1, 1, 0.55)
    readonly property color red: "#ff3b30"

    // Glass: the light of its body, and what is behind it where the compositor cannot know (see Pane.qml).
    readonly property color glassBody: dark ? "#18181b" : "#fbfbfd"
    property var ground: null
    property bool bar: false              // it is for the bar of a window: its controls are as high as the bar lets them be (Corner.CONTROL), and what is on is gray
    property bool inlaid: false           // it lies on the glass of the compositor: no glass on glass, only a breath of light
    readonly property color inlay: dark ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(1, 1, 1, 0.55)
    property real bend: 1                 // how much the edge of the glass bends what is behind it
}
