pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner
import "../../shell/kit"
import "../../shell/physics"
import "../../shell/physics/Newton.js" as Newton
import "Menus.js" as Menus
import "Sum.js" as Sum

// The calculator. What is typed is a line of text, with its result below while it is being typed.
// The keys are rubber: one that is pressed sends a wave through the others, weaker with the distance. They stand as on the calculator of a Mac:
// what clears and the percent sign on top, the signs in orange at the right, six more columns at the left of a scientific one.
FocusScope {
    id: sigma
    required property var look
    property bool science: false
    property bool degrees: true
    property bool tape: false
    property bool second: false           // the other half of the function keys
    property real memory: 0               // what m+ and m− add up
    property bool converts: false         // the line is a quantity, and below it is the same in another unit
    property string from: "in"
    property string to: "cm"
    readonly property string kind: { const u = Sum.unitOf(from); return u ? u.kind : "" }
    readonly property var usual: ({ Length: ["in", "cm"], Mass: ["lb", "kg"], Time: ["h", "min"], Temperature: ["°F", "°C"], Speed: ["mph", "km/h"], Area: ["ft²", "m²"], Volume: ["gal", "L"], Force: ["lbf", "N"], Pressure: ["psi", "bar"], Energy: ["kcal", "kJ"], Power: ["hp", "kW"], Angle: ["°", "rad"], Data: ["MB", "MiB"] })
    function measure(kind) { from = usual[kind][0]; to = usual[kind][1] }
    function unit(first, u) {             // the other one follows when it measures something else
        const k = Sum.unitOf(u).kind, other = Sum.unitOf(first ? to : from).kind
        if (k !== other) { const two = usual[k]; if (first) to = two[0] === u ? two[1] : two[0]; else from = two[0] === u ? two[1] : two[0] }
        if (first) from = u; else to = u
    }
    signal menuWanted(var item, var items, var then)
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
        case "mc": memory = 0; return
        case "m+": case "m−": if (!now.wrong && !now.empty) memory += key === "m+" ? now.value : -now.value; return
        case "mr": return type(Sum.show(memory, false).replace("-", "−"))
        case "EE": return type("E")
        case "Rand": return type(Math.random().toFixed(12))
        case "ʸ√x": return type("^(1/")
        case "10ˣ": return type("10^")
        case "2ˣ": return type("2^")
        case "eˣ": return type("e^")
        case "³√": return type("cbrt(")
        case "√": return type("√(")
        case "sin⁻¹": case "cos⁻¹": case "tan⁻¹": case "sinh⁻¹": case "cosh⁻¹": case "tanh⁻¹": return type("a" + key.slice(0, -2) + "(")
        case "log₁₀": return type("log(")
        case "log₂": return type("log2(")
        }
        type(/^[a-z]{2,}2?$/.test(key) && key !== "ans" ? key + "(" : key)
    }

    Keys.onPressed: e => {
        e.accepted = true
        const command = e.modifiers & (Qt.ControlModifier | Qt.MetaModifier)
        if (command && e.key === Qt.Key_C) { if (e.modifiers & Qt.ShiftModifier) chosen("convert"); else copied(line) }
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
        anchors { left: parent.left; right: parent.right; top: parent.top; leftMargin: sigma.edge + 4; rightMargin: sigma.edge + 4 }
        height: sigma.head - sigma.gap
        clip: true
        Item {
            x: shake.value
            width: parent.width
            height: parent.height
            Text {
                id: before
                visible: sigma.done && sigma.history.length > 0 && !sigma.converts
                anchors { right: parent.right; top: parent.top }
                width: Math.min(implicitWidth, parent.width)
                elide: Text.ElideLeft
                textFormat: Text.PlainText
                text: visible ? sigma.history[0].sum : ""
                color: sigma.look.quiet
                font { family: sigma.look.font; pixelSize: 14 }
            }
            Text {
                id: typed
                readonly property string part: sigma.done ? Sum.show(sigma.answer) + (sigma.history.length && sigma.history[0].shown.includes(" ") ? sigma.history[0].shown.slice(sigma.history[0].shown.indexOf(" ")) : "") : sigma.line || "0"
                readonly property real most: sigma.converts ? 26 : 38
                readonly property real fits: Math.min(1, (display.width - anchors.rightMargin) / Math.max(1, measure.advanceWidth))
                anchors { right: parent.right; rightMargin: sigma.converts ? sigma.units : 0 }
                y: (sigma.converts ? 0 : 22) + land.value
                textFormat: Text.PlainText
                text: part
                color: sigma.look.text
                font { family: sigma.look.font; pixelSize: Math.max(17, Math.floor(most * fits)); weight: Font.Light }
                TextMetrics { id: measure; text: typed.part; font { family: sigma.look.font; pixelSize: typed.most; weight: Font.Light } }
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
                visible: !sigma.converts && !sigma.done && sigma.line !== "" && text !== "" && text !== sigma.line
                text: sigma.now.wrong ? sigma.now.wrong : sigma.now.open ? "" : "= " + Sum.show(sigma.now.value) + (sigma.now.unit ? " " + sigma.now.unit : "")
                color: sigma.now.wrong ? sigma.look.red : sigma.look.quiet
                font { family: sigma.look.font; pixelSize: 13 }
            }
        }
        Text { visible: !sigma.degrees && sigma.science; anchors { left: parent.left; bottom: parent.bottom } text: "Rad"; color: sigma.look.quiet; font { family: sigma.look.font; pixelSize: 13 } }
        Text {                            // the same in the other unit
            visible: sigma.converts
            anchors { right: parent.right; rightMargin: sigma.units; bottom: parent.bottom; bottomMargin: 4 }
            width: Math.min(implicitWidth, parent.width - sigma.units)
            elide: Text.ElideRight
            text: { if (!sigma.converts) return ""; try { return Sum.show(Sum.convert(sigma.now.wrong || sigma.now.empty && sigma.line ? 0 : sigma.now.value, sigma.from, sigma.to)) } catch (e) { return "–" } }
            color: sigma.look.text
            font { family: sigma.look.font; pixelSize: 26; weight: Font.Light }
        }
        component Unit: GlassButton {
            id: unit
            property bool first
            visible: sigma.converts
            anchors.right: parent.right
            look: sigma.look
            flat: true
            width: sigma.units - 4
            height: 26
            text: first ? sigma.from : sigma.to
            onClicked: sigma.menuWanted(unit, Menus.units(text), u => sigma.unit(unit.first, u))
        }
        Unit { first: true; y: 4 }
        Unit { first: false; anchors { bottom: parent.bottom; bottomMargin: 8 } }
        Rectangle { visible: sigma.converts; width: parent.width; height: 1; y: parent.height / 2 - 2; color: sigma.look.line }
        TapHandler { acceptedButtons: Qt.LeftButton; onDoubleTapped: sigma.copied(sigma.line) }
    }

    // ---- the keys -------------------------------------------------------------------------------
    readonly property var plain: [["⌫", "AC", "%", "÷"], ["7", "8", "9", "×"], ["4", "5", "6", "−"], ["1", "2", "3", "+"], ["±", "0", ".", "="]]
    readonly property var firsts: [["(", ")", "mc", "m+", "m−", "mr"], ["2nd", "x²", "x³", "xʸ", "eˣ", "10ˣ"], ["1/x", "√", "³√", "ʸ√x", "ln", "log₁₀"], ["x!", "sin", "cos", "tan", "e", "EE"], ["Rand", "sinh", "cosh", "tanh", "π", "deg"]]
    readonly property var seconds: [["(", ")", "mc", "m+", "m−", "mr"], ["2nd", "x²", "x³", "xʸ", "φ", "2ˣ"], ["1/x", "√", "³√", "ʸ√x", "abs", "log₂"], ["x!", "sin⁻¹", "cos⁻¹", "tan⁻¹", "e", "EE"], ["Rand", "sinh⁻¹", "cosh⁻¹", "tanh⁻¹", "π", "deg"]]
    readonly property int more: 6         // columns of functions
    readonly property var keys: { const out = []; for (let r = 0; r < 5; ++r) out.push(...(science ? (second ? seconds : firsts)[r] : []), ...plain[r]); return out }
    readonly property int columns: science ? more + 4 : 4
    readonly property real key: 48        // how large a key is when nobody has changed the window
    readonly property real gap: 6
    readonly property real edge: 2 * Corner.RIM // the clear edge of the glass, and as much again between it and the keys
    readonly property real head: 82       // the line above them
    readonly property real units: 62      // for the name of a unit beside it
    readonly property real cell: Math.min(wide, (height - head - edge - gap * 4) / 5)
    readonly property real wide: (width - 2 * edge - gap * (columns - 1)) / columns
    readonly property color sign: look.dark ? "#ff9f0a" : "#ff9500"

    Repeater {
        id: caps
        model: sigma.columns * 5
        Item {
            id: cap
            required property int index
            readonly property string key: sigma.keys[index] || ""
            readonly property bool sign: "÷×−+=".includes(key) && key !== ""
            readonly property bool grey: ["AC", "%", "⌫"].includes(key)
            readonly property bool extra: sigma.science && index % sigma.columns < sigma.more
            readonly property bool lit: key === "2nd" && sigma.second || key === "mr" && sigma.memory !== 0
            x: sigma.edge + index % sigma.columns * (sigma.wide + sigma.gap)
            y: sigma.head + Math.floor(index / sigma.columns) * (sigma.cell + sigma.gap)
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
                color: cap.sign ? sigma.sign : cap.lit ? sigma.look.text : sigma.look.dark ? Qt.rgba(1, 1, 1, cap.grey ? 0.28 : cap.extra ? 0.09 : 0.17) : cap.grey ? Qt.rgba(0, 0, 0, 0.16) : cap.extra ? Qt.rgba(0, 0, 0, 0.06) : Qt.rgba(1, 1, 1, 0.75)
                Rectangle { anchors.fill: parent; radius: parent.radius; color: cap.sign ? "#ffffff" : sigma.look.text; opacity: touch.pressed ? 0.18 : over.hovered ? 0.06 : 0 }
            }
            Glyph { visible: cap.key === "⌫"; anchors.centerIn: parent; name: "delete"; size: 20; line: 1.8; color: sigma.look.text }
            Text {
                visible: cap.key !== "⌫"
                anchors.centerIn: parent
                text: cap.key === "deg" ? (sigma.degrees ? "Rad" : "Deg") : cap.key === "AC" && sigma.line && !sigma.done ? "C" : cap.key
                color: cap.sign ? "#ffffff" : cap.lit ? (sigma.look.dark ? "#1c1c1e" : "#ffffff") : sigma.look.text
                font { family: sigma.look.font; pixelSize: cap.sign ? 25 : sigma.science && cap.index % sigma.columns < sigma.more ? (cap.key.length > 5 ? 11 : cap.key.length > 3 ? 13 : 15) : 21; weight: cap.sign ? Font.Normal : Font.Medium }
            }
            Accessible.role: Accessible.Button
            Accessible.name: cap.key
            HoverHandler { id: over }
            TapHandler { id: touch; onTapped: { sigma.wave(cap.index); sigma.press(cap.key); sigma.forceActiveFocus() } }
        }
    }
}
