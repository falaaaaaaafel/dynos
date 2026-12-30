import QtQuick
import "../../shell/look/EdgeFade.js" as EdgeFade

// Lets the bar of the window fade away with the controls, and come back at the same place. AppFrame has no word for this yet
// (`barShown`), so the bar and the blur below it are looked up: the bar is what the lights stand on, the blur is what has a frost.
Item {
    id: fade
    required property var frame
    property real light: 1
    property bool film: false             // then the bar is a shade, not a page of its own: the picture goes on below it
    property bool glass: false            // something of glass stands in the bar: only then is it worth to blur what lies behind
    readonly property bool found: bar !== null && edge !== null
    property var bar: null
    property var edge: null

    Component.onCompleted: {
        const back = frame.sheetLook.ground.of
        for (const c of back.children) if ("frost" in c) edge = c
        for (const c of frame.children) for (const inner of c.children) if ("lit" in inner && "minimize" in inner) bar = c
    }
    Binding { target: fade.frame.barLook.ground; property: "live"; value: fade.glass && fade.light > 0 }
    Binding { target: fade.bar; when: fade.bar !== null; property: "opacity"; value: fade.light }
    Binding { target: fade.bar; when: fade.bar !== null; property: "visible"; value: fade.light > 0 } // glass that is not seen must not be drawn
    // At the height of the title 45 % of the light is left: white letters on a white film have 4.7 : 1.
    Binding { target: fade.edge; when: fade.edge !== null; property: "frost"; value: fade.film ? EdgeFade.FROST : EdgeFade.WORDS }
    Binding { target: fade.edge; when: fade.edge !== null; property: "opacity"; value: fade.light }
    Binding { target: fade.edge; when: fade.edge !== null; property: "visible"; value: fade.light > 0 }
}
