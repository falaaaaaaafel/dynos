pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner
import "../../shell/kit"
import "../../shell/physics"
import "../../shell/physics/Newton.js" as Newton
import "Sum.js" as Sum

// The calculator. What is typed is a line of text, with its result below while it is being typed.
// The keys are rubber: one that is pressed sends a wave through the others, weaker with the distance.
FocusScope {
    id: sigma
    required property var look
    property bool science: false
    property bool degrees: true
    property bool tape: false
    property bool second: false           // the other half of the function keys
    property var history: []              // [{ sum, shown, plain }], the newest first
    property string line: ""
    property int cursor: 0
    property real answer: 0
    property bool done: false             // the line is a result: a digit starts anew, a sign goes on with it
    property string kept: ""              // that result as it is written, with twelve digits …
    property real exact: 0                // … and with all of them: 1÷3, and then ×3, is 1
    readonly property var now: look_up()
    signal copied(string text)
    signal pasteWanted()
    signal chosen(string id)              // one of the menus, by its key

    function look_up() {
        const from = line.startsWith("−") ? 1 : 0, after = line.slice(from + kept.length) // ± puts one in front of it
        const text = kept && line.startsWith(kept, from) && !/^[\d.,eE]/.test(after) ? line.slice(0, from) + "(" + exact + ")" + after : line
        try { const r = Sum.work(text, degrees, answer); return { value: r.value, unit: r.unit, wrong: "", empty: !!r.empty } }
        catch (e) { return { value: 0, unit: "", wrong: e.message, empty: true, open: e.message === "" } }
    }
    function type(what) {
        if (done && /^[\d.(πA-Za-z√]/.test(what)) { line = kept = ""; cursor = 0 }
        else if (done && line.startsWith("-") && /^[\^²³!]/.test(what)) { line = kept = "(" + line + ")"; cursor = line.length } // −5 squared is 25
        done = false
        line = line.slice(0, cursor) + what + line.slice(cursor)
        cursor += what.length
    }
    function erase() {
        if (done) return clear()
        if (!cursor) return
        const word = /[A-Za-z√]+\d*\($/.exec(line.slice(0, cursor)), n = word ? word[0].length : 1 // "sin(" goes as a whole
        line = line.slice(0, cursor - n) + line.slice(cursor)
        cursor -= n
    }
    function clear() { line = kept = ""; cursor = 0; done = false; land.jump(0) }
    function recall(sum) { kept = ""; line = sum; cursor = sum.length; done = false }
    function equals() {
        if (now.empty || done) { if (now.wrong) shake.kick(900); return }
        const shown = Sum.show(now.value) + (now.unit ? " " + now.unit : ""), plain = Sum.show(now.value, false), value = now.value
        history = [{ sum: line, shown: shown, plain: plain }].concat(history).slice(0, 200)
        answer = exact = value
        kept = plain
        land.jump(-46)                    // the result falls into the line, and bounces
        land.goal = 0
        line = plain
        cursor = plain.length
        done = true
    }
    function negate() {
        if (done && line.startsWith("-")) { line = kept = line.slice(1); exact = -exact; cursor = line.length; done = false; return }
        const m = /(^|[+\-−×÷*\/(^])(−?)([\d.,]+)$/.exec(line.slice(0, cursor))
        if (done || !m) { line = line.startsWith("−(") && line.endsWith(")") ? line.slice(2, -1) : line.startsWith("−") && done ? line.slice(1) : done ? "−" + line : "−(" + line + ")"; cursor = line.length; done = false; return }
        const from = cursor - m[3].length - m[2].length, put = m[2] ? m[3] : "−" + m[3]
        line = line.slice(0, from) + put + line.slice(cursor)
        cursor = from + put.length
    }
    function press(key) {
        switch (key) {
        case "=": return equals()
        case "AC": return clear()
        case "⌫": return erase()
        case "±": return negate()
        case "2nd": second = !second; return
        case "deg": degrees = !degrees; return
        case "xʸ": return type("^")
        case "x²": return type("²")
        case "x³": return type("³")
        case "1/x": return done || !line ? type("1/" + (done ? "ans" : "")) : type("^(-1)")
        case "x!": return type("!")
        case "10ˣ": return type("10^")
        case "2ˣ": return type("2^")
        case "eˣ": return type("e^")
        case "³√": return type("cbrt(")
        case "√": return type("√(")
        case "sin⁻¹": case "cos⁻¹": case "tan⁻¹": return type("a" + key.slice(0, 3) + "(")
        }
        type(/^[a-z]{2,}2?$/.test(key) && key !== "ans" ? key + "(" : key)
    }

    Keys.onPressed: e => {
        e.accepted = true
        const command = e.modifiers & (Qt.ControlModifier | Qt.MetaModifier)
        if (command && e.key === Qt.Key_C) copied(line)
        else if (command && e.key === Qt.Key_V) pasteWanted()
        else if (command) {
            const id = { [Qt.Key_1]: "basic", [Qt.Key_2]: "science", [Qt.Key_T]: "tape", [Qt.Key_W]: "close" }[e.key]
            if (id) chosen(id); else e.accepted = false
        }
        else if (e.key === Qt.Key_Return || e.key === Qt.Key_Enter || e.text === "=") tap("=")
        else if (e.key === Qt.Key_Backspace) tap("⌫")
        else if (e.key === Qt.Key_Escape) tap("AC")
        else if (e.key === Qt.Key_Left) { cursor = Math.max(0, cursor - 1); done = false }
        else if (e.key === Qt.Key_Right) { cursor = Math.min(line.length, cursor + 1); done = false }
        else if (e.key === Qt.Key_Home) cursor = 0
        else if (e.key === Qt.Key_End) cursor = line.length
        else if (e.text && e.text >= " ") { const nice = { "*": "×", "/": "÷", "-": "−" }[e.text] || e.text; if (!tap(nice)) type(nice) }
        else e.accepted = false
    }
    function tap(key) {                   // a key of the keyboard moves the one on the screen
        const at = keys.findIndex(k => k === key)
        if (at < 0) return false
        wave(at)
        press(key)
        return true
    }
    function wave(at) {
        const from = caps.itemAt(at)
        for (let i = 0; i < caps.count; ++i) {
            const to = caps.itemAt(i), far = Math.hypot(to.x - from.x, to.y - from.y) / (cell + gap)
            to.push(-9 / (1 + far * far * 1.4), far * 0.018)  // it runs outwards at 55 keys per second
        }
    }

    // ---- the line -----------------------------------------------------------------------------
    Body { id: land; size: 60; material: Newton.RUBBER; goal: 0; fine: 0.1 }
    Body { id: shake; size: 40; material: Newton.RUBBER; goal: 0; fine: 0.1 }
    Item {
        id: display
        anchors { left: parent.left; right: parent.right; top: parent.top; topMargin: Corner.PLATE; leftMargin: Corner.PAD; rightMargin: Corner.PAD }
        height: 84
        clip: true
        Item {
            x: shake.value
            width: parent.width
            height: parent.height
            Text {
                id: before
                visible: sigma.done && sigma.history.length > 0
                anchors { right: parent.right; top: parent.top; topMargin: 6 }
                width: Math.min(implicitWidth, parent.width)
                elide: Text.ElideLeft
                text: visible ? sigma.history[0].sum : ""
                color: sigma.look.quiet
                font { family: sigma.look.font; pixelSize: 14 }
            }
            Text {
                id: typed
                readonly property string part: sigma.done ? Sum.show(sigma.answer) + (sigma.history.length && sigma.history[0].shown.includes(" ") ? sigma.history[0].shown.slice(sigma.history[0].shown.indexOf(" ")) : "") : sigma.line || "0"
                readonly property real fits: Math.min(1, display.width / Math.max(1, measure.advanceWidth))
                anchors.right: parent.right
                y: 26 + land.value
                text: part
                color: sigma.look.text
                font { family: sigma.look.font; pixelSize: Math.max(17, Math.floor(38 * fits)); weight: Font.Light }
                TextMetrics { id: measure; text: typed.part; font { family: sigma.look.font; pixelSize: 38; weight: Font.Light } }
            }
            Rectangle {                   // the cursor, when it is not at the end
                visible: !sigma.done && sigma.cursor < sigma.line.length
                width: 2
                height: typed.height * 0.8
                radius: 1
                color: sigma.look.accent
                x: typed.x + typed.width - rest.advanceWidth - 1
                anchors.verticalCenter: typed.verticalCenter
                TextMetrics { id: rest; text: sigma.line.slice(sigma.cursor); font: typed.font }
            }
            Text {
                anchors { right: parent.right; bottom: parent.bottom }
                visible: !sigma.done && sigma.line !== "" && text !== "" && text !== sigma.line
                text: sigma.now.wrong ? sigma.now.wrong : sigma.now.open ? "" : "= " + Sum.show(sigma.now.value) + (sigma.now.unit ? " " + sigma.now.unit : "")
                color: sigma.now.wrong ? sigma.look.red : sigma.look.quiet
                font { family: sigma.look.font; pixelSize: 13 }
            }
        }
        TapHandler { acceptedButtons: Qt.LeftButton; onDoubleTapped: sigma.copied(sigma.line) }
    }

    // ---- the keys -------------------------------------------------------------------------------
    readonly property var plain: [["AC", "±", "%", "÷"], ["7", "8", "9", "×"], ["4", "5", "6", "−"], ["1", "2", "3", "+"], ["⌫", "0", ".", "="]]
    readonly property var firsts: [["2nd", "(", ")", "ans", "deg"], ["x²", "x³", "xʸ", "eˣ", "10ˣ"], ["1/x", "√", "³√", "ln", "log"], ["x!", "sin", "cos", "tan", "e"], ["G", "g", "c", "h", "π"]]
    readonly property var seconds: [["2nd", "(", ")", "ans", "deg"], ["x²", "x³", "xʸ", "2ˣ", "10ˣ"], ["1/x", "√", "³√", "log2", "abs"], ["x!", "sin⁻¹", "cos⁻¹", "tan⁻¹", "φ"], ["kB", "NA", "R", "ħ", "π"]]
    readonly property var keys: { const out = []; for (let r = 0; r < 5; ++r) out.push(...(science ? (second ? seconds : firsts)[r] : []), ...plain[r]); return out }
    readonly property int columns: science ? 9 : 4
    readonly property real gap: 8
    readonly property real cell: Math.min((width - 2 * Corner.PLATE - gap * (columns - 1)) / columns, (height - display.y - display.height - 2 * Corner.PLATE - gap * 4) / 5)
    readonly property real wide: (width - 2 * Corner.PLATE - gap * (columns - 1)) / columns

    Repeater {
        id: caps
        model: sigma.columns * 5
        Item {
            id: cap
            required property int index
            readonly property string key: sigma.keys[index] || ""
            readonly property bool sign: "÷×−+=".includes(key) && key !== ""
            readonly property bool grey: ["AC", "±", "%", "⌫"].includes(key) || sigma.science && index % 9 < 5
            readonly property bool lit: key === "2nd" && sigma.second
            x: Corner.PLATE + index % sigma.columns * (sigma.wide + sigma.gap)
            y: display.y + display.height + Corner.PLATE + Math.floor(index / sigma.columns) * (sigma.cell + sigma.gap)
            width: sigma.wide
            height: sigma.cell
            function push(speed, after) { if (after < 0.001) dent.kick(speed); else { late.by = speed; late.interval = after * 1000; late.restart() } }
            Timer { id: late; property real by; onTriggered: dent.kick(by) }
            Body { id: dent; size: sigma.cell; material: Newton.RUBBER; fine: 0.002; goal: touch.pressed ? -0.12 : 0 }
            // Pressed rubber keeps its volume: flatter is wider.
            transform: Scale { origin.x: cap.width / 2; origin.y: cap.height / 2; readonly property var s: Newton.squash(dent.value); yScale: s.tall; xScale: Math.min(s.wide, 1 + sigma.gap / cap.width) }
            Rectangle {
                anchors.fill: parent
                radius: Math.min(height / 2, width / 2)
                color: cap.sign || cap.lit ? sigma.look.accent : cap.grey ? (sigma.look.dark ? "#48484c" : "#d4d4d9") : (sigma.look.dark ? "#333336" : "#ececef")
                Rectangle { anchors.fill: parent; radius: parent.radius; color: cap.sign ? "#ffffff" : sigma.look.text; opacity: touch.pressed ? 0.18 : over.hovered ? 0.06 : 0 }
            }
            Glyph { visible: cap.key === "⌫"; anchors.centerIn: parent; name: "delete"; size: 20; line: 1.8; color: sigma.look.text }
            Text {
                visible: cap.key !== "⌫"
                anchors.centerIn: parent
                text: cap.key === "deg" ? (sigma.degrees ? "Deg" : "Rad") : cap.key === "AC" && sigma.line && !sigma.done ? "C" : cap.key
                color: cap.sign || cap.lit ? "#ffffff" : sigma.look.text
                font { family: sigma.look.font; pixelSize: cap.sign ? 25 : sigma.science && cap.index % 9 < 5 ? 15 : 21; weight: cap.sign ? Font.Normal : Font.Medium }
            }
            Accessible.role: Accessible.Button
            Accessible.name: cap.key
            HoverHandler { id: over }
            TapHandler { id: touch; onTapped: { sigma.wave(cap.index); sigma.press(cap.key); sigma.forceActiveFocus() } }
        }
    }
}
