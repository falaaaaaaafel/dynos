pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes
import "../../shell/physics"
import "../../shell/physics/Newton.js" as Newton
import "logo.js" as Logo

// What `spectrum` asks for (OSC 7717): the logo and a few quiet lines about this computer. The pill of the logo falls onto
// it when it comes, and again when it is touched: with the gravity and the bounce of everything else in dynOS.
Item {
    id: portrait
    required property var picture         // { rows, began, words: [title, more, name, value, name, value…] }
    required property size cell
    required property color ink
    required property color ground
    required property string font
    property bool still: false

    readonly property int lines: (picture.words.length - 2) / 2
    readonly property real letter: Math.round(cell.height * 0.7 * 2) / 2
    readonly property real large: Math.round(cell.height * 0.92 * 2) / 2
    // From the head of the title to the foot of the last line: the logo is exactly as high.
    readonly property real step: Math.round(cell.height * 1.14)
    readonly property real first: Math.round(large * 0.36 + cell.height * 1.36)             // from the middle of the title to that of the first line
    readonly property real high: large * 0.364 + first + step * (lines - 1) + letter * 0.364 // a capital of Inter is 0.727 em high
    readonly property real above: ((picture.rows - 1) * cell.height - high) / 2 // the prompt keeps its distance
    readonly property real unit: high / (Logo.LOWER - Logo.UPPER)
    readonly property real side: cell.width * 4                                    // where the body of the logo begins
    readonly property real column: side + (Logo.RIGHT - Logo.LEFT) * unit * 1.62      // and the text: the golden section
    readonly property color quiet: Qt.tint(ground, Qt.alpha(ink, 0.52))

    implicitWidth: column + letter * 24
    implicitHeight: picture.rows * cell.height

    // ---- time -------------------------------------------------------------------------------------------------
    property real age: 1e3                // seconds since it came
    property real speed: 0                // of the throw that the pill is in
    readonly property var fall: Newton.bounceAt(speed, Newton.world.restitution * Newton.world.amount, Math.max(0, age))
    property int hits: fall.hits
    onHitsChanged: if (hits > 0 && fall.impact > 0) dip.kick(fall.impact * 0.12)
    Body { id: dip; size: 100 * portrait.unit; material: Newton.GEL }
    FrameAnimation { running: portrait.age < 2.5 && !(portrait.fall.done && portrait.age > 0.6); onTriggered: portrait.age += Math.min(frameTime, 0.05) }
    function drop(height) {
        speed = Newton.jumpTo(height)
        age = 0
    }
    Component.onCompleted: {
        if (still || Date.now() - picture.began > 600) return
        drop(unit * 34)
        age = speed / Newton.g()          // from the highest point on
        shown = 0
        come.start()
    }
    property real shown: 1
    NumberAnimation { id: come; target: portrait; property: "shown"; to: 1; duration: 420 }
    function there(i) { return Math.max(0, Math.min(1, shown * (1 + lines * 0.16) * 1.6 - i * 0.22)) } // one line after the other

    // ---- the logo ---------------------------------------------------------------------------------------------
    Item {
        id: logo
        x: portrait.side
        y: portrait.above + dip.value
        width: (Logo.RIGHT - Logo.LEFT) * portrait.unit
        height: portrait.high
        opacity: Math.min(1, portrait.shown * 2.5)
        Shape {
            x: -Logo.LEFT * portrait.unit
            y: -Logo.UPPER * portrait.unit
            preferredRendererType: Shape.CurveRenderer
            ShapePath { strokeWidth: -1; fillColor: portrait.ink; PathSvg { path: Logo.body(portrait.unit) } }
        }
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            y: -portrait.fall.y
            width: Logo.PILL.width * portrait.unit
            height: Logo.PILL.height * portrait.unit
            radius: height / 2
            antialiasing: true
            color: portrait.ink
        }
        TapHandler { enabled: Newton.world.amount > 0; onTapped: portrait.drop(portrait.unit * 26) }
    }

    // ---- the words --------------------------------------------------------------------------------------------
    component Words: Text {
        property real middle
        y: Math.round(middle - height / 2)
        textFormat: Text.PlainText
        color: portrait.ink
        font { family: portrait.font; pixelSize: portrait.letter }
    }
    Words {
        id: name
        x: portrait.column
        middle: portrait.above + portrait.large * 0.364
        text: portrait.picture.words[0]
        font { pixelSize: portrait.large; weight: Font.DemiBold; letterSpacing: -0.2 }
        opacity: portrait.there(0)
    }
    Words {
        x: name.x + name.width + portrait.letter * 0.5
        anchors.baseline: name.baseline
        text: portrait.picture.words[1]
        color: portrait.quiet
        font.pixelSize: portrait.large
        opacity: name.opacity
    }
    Repeater {
        model: portrait.lines
        Item {
            id: line
            required property int index
            opacity: portrait.there(index + 1)
            readonly property real middle: name.middle + portrait.first + index * portrait.step
            Words { x: portrait.column; middle: line.middle; text: portrait.picture.words[2 + line.index * 2]; color: portrait.quiet }
            Words { x: portrait.column + portrait.letter * 7.6; middle: line.middle; text: portrait.picture.words[3 + line.index * 2] }
        }
    }
}
