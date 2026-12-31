import QtQuick
import "../look"
import "../physics"
import "../physics/Newton.js" as Newton

// A button of a toolbar: a capsule of glass with an icon, a word, or both.
Item {
    id: button
    required property var look
    property string glyph: ""
    property string text: ""
    property bool on: false
    property bool accent: false           // the one that Return presses
    property bool flat: false             // inside a capsule that others share
    property string hint: ""
    readonly property alias pressed: touch.pressed
    signal clicked(int modifiers)

    implicitHeight: 32
    implicitWidth: Math.max(implicitHeight, row.implicitWidth + (text ? 24 : 14))
    opacity: enabled ? 1 : 0.35
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: text || hint
    Keys.onSpacePressed: button.clicked(0)

    Body { id: press; size: button.width; material: Newton.RUBBER; fine: 0.001; goal: touch.pressed ? -0.05 : 0 }
    transform: Scale { origin.x: button.width / 2; origin.y: button.height / 2; xScale: 1 - press.value * 0.6; yScale: 1 + press.value * 1.6 }

    Pane {
        anchors.fill: parent
        visible: !button.flat
        look: button.look
        radius: height / 2
        shadow: 0
        contrast: 4.5
        clear: button.accent ? 0.15 : 0.8
        body: button.accent ? button.look.accent : button.look.glassBody
    }
    Rectangle {
        anchors.fill: parent
        anchors.margins: button.flat ? 2 : 0
        radius: height / 2
        color: button.on ? button.look.accent : button.look.hover
        opacity: button.on ? 1 : over.hovered || touch.pressed ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 90 } }
    }
    Rectangle { anchors.fill: parent; radius: height / 2; color: "transparent"; visible: button.activeFocus; border { width: 2; color: button.look.accent } }
    Row {
        id: row
        anchors.centerIn: parent
        spacing: 6
        Glyph { anchors.verticalCenter: parent.verticalCenter; visible: button.glyph !== ""; name: button.glyph; size: 17; line: 1.9; color: words.color }
        Text {
            id: words
            anchors.verticalCenter: parent.verticalCenter
            visible: text !== ""
            text: button.text
            color: button.on || button.accent ? "#ffffff" : button.look.text
            font { family: button.look.font; pixelSize: 13; weight: Font.Medium }
        }
    }
    HoverHandler { id: over }
    TapHandler { id: touch; gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: button.clicked(touch.point.modifiers) } // the press is its own: nothing below the button hears of it
}
