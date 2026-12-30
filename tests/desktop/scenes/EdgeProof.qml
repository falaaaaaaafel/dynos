import QtQuick
import "../shell/kit"

// Upright lines one pixel wide, seen through the edges: how much of them is left tells how sharp and how light each row is. Left: a view in the
// middle of its way. Then one at its beginning, one that has just left it, one that all fits in, and the first one lying on its side.
Rectangle {
    id: scene
    implicitWidth: 500
    implicitHeight: 300
    color: "black"
    property bool set: false
    component Lines: Flickable {
        id: page
        property real to: 0
        property bool lies: false
        property alias roller: roller
        property real extent: 900
        width: lies ? 300 : 80; height: lies ? 80 : 300
        contentWidth: lies ? extent : width; contentHeight: lies ? height : extent
        Repeater { model: 40; Rectangle { required property int index; color: "white"; x: page.lies ? 0 : index * 2; y: page.lies ? index * 2 : 0; width: page.lies ? page.extent : 1; height: page.lies ? 1 : page.extent } }
        Scroller { id: roller; parent: page.parent; view: page; sideways: page.lies }
    }
    Item { width: 100; height: 300; Lines { id: middle; to: 300 } }
    Item { x: 100; width: 100; height: 300; Lines { id: first } }
    Item { x: 200; width: 100; height: 300; Lines { id: left; to: 9 } }
    Item { x: 300; width: 100; height: 300; Lines { id: whole; extent: 300 } }
    Item { x: 400; width: 100; height: 300; clip: true; Lines { id: lying; lies: true; to: 300; transform: [Rotation { angle: 90 }, Translate { x: 80 }] } }
    function at(t) { if (!set && t > 0.1) { set = true; for (const p of [middle, first, left, whole, lying]) p.roller.put(p.to) } }
}
