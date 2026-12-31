import QtQuick
import QtTest
import "../../../profile/airootfs/usr/share/dynos/shell/kit"
Item {
    id: root; width: 900; height: 100
    property var hits: ({})
    function hit(n) { const h = Object.assign({}, hits); h[n] = (h[n] || 0) + 1; hits = h }
    Item { anchors.fill: parent; TapHandler { onTapped: root.hit("below left") } TapHandler { acceptedButtons: Qt.RightButton; onTapped: root.hit("below right") } DragHandler { target: null; onActiveChanged: root.hit("below drag") } WheelHandler { onWheel: root.hit("below wheel") } }
    MouseArea { anchors.fill: parent; onClicked: root.hit("below mouse") }
    Shield { id: shield; anchors.fill: parent; onTouched: root.hit("touched") }
    Item { x: 0; width: 80; height: 100; TapHandler { onTapped: root.hit("button") } }
    Item { id: knob; x: 100; width: 80; height: 100; DragHandler { target: null; onActiveChanged: root.hit("slider") } }
    TextInput { id: words; x: 200; width: 180; height: 100; text: "one two three four five"; selectByMouse: true; font.pixelSize: 16 }
    MouseArea { x: 400; width: 80; height: 100; onClicked: root.hit("area") }
    Item { x: 500; width: 80; height: 100; TapHandler { acceptedButtons: Qt.RightButton; onTapped: root.hit("right") } }
    Flickable { id: flick; x: 600; width: 80; height: 100; contentHeight: 400; Item { width: 80; height: 400; TapHandler { onTapped: root.hit("row") } } }
    MouseArea { x: 800; width: 80; height: 100; onClicked: root.hit("under a button"); Item { anchors.fill: parent; TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: root.hit("glass button") } } }
    TestCase {
        name: "Shield"; when: windowShown
        function same(want, what) { const f = o => JSON.stringify(Object.entries(o).sort()); compare(f(root.hits), f(want), what); root.hits = {} }
        function test_a() {
            mouseClick(root, 40, 50); same({ button: 1 }, "button")
            mouseDrag(root, 110, 50, 50, 0); compare(root.hits.slider, 2, "slider " + JSON.stringify(root.hits)); compare(root.hits["below drag"], undefined); root.hits = {}
            mouseDrag(root, 203, 10, 90, 0); verify(words.selectedText.length > 3, "text " + words.selectedText); same({}, "text")
            mouseClick(root, 440, 50); same({ area: 1 }, "area")
            mouseClick(root, 540, 50, Qt.RightButton); same({ right: 1 }, "right")
            mouseClick(root, 640, 50); same({ row: 1 }, "row")
            mouseWheel(root, 640, 50, 0, -120); wait(50); verify(flick.contentY > 0); mouseWheel(root, 740, 50, 0, -120); same({}, "wheel")
            mouseClick(root, 740, 50); same({ touched: 1 }, "empty")
            mouseClick(root, 740, 50, Qt.RightButton); same({ touched: 1 }, "empty right")
            mouseDrag(root, 740, 50, 60, 0); compare(root.hits["below drag"], undefined, "drag"); root.hits = {}
            mouseClick(root, 840, 50); same({ "glass button": 1 }, "button over an area")
            shield.enabled = false; mouseClick(root, 390, 20); same({ "below mouse": 1 }, "off")
            shield.enabled = true; shield.visible = false; wait(600); mouseClick(root, 392, 60); same({ "below mouse": 1 }, "away")
        }
    }
}
