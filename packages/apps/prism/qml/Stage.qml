pragma ComponentBehavior: Bound
import QtQuick
import Prism
import "../../shell/look"
import "../../shell/physics"
import "../../shell/physics/Newton.js" as Newton
import "Layout.js" as Layout

// Where a document is looked at and worked on. Pages lie on a table that is pushed, thrown and pinched; the tools of the bench work on
// them where they lie. One Stage for each tab.
FocusScope {
    id: stage
    required property var look
    required property Folio folio
    required property var space
    readonly property alias bench: bench
    readonly property alias glide: glide
    readonly property bool pdf: folio.kind === "pdf"

    // ---- how it is laid out -----------------------------------------------------------------------------------------------------
    property bool flowing: pdf            // all pages below each other, or one at a time
    property bool two: false
    property bool cover: false            // two pages: the first one alone
    property string fit: pdf ? "width" : "auto" // "fit", "width", "auto", or "" for a zoom of one's own
    property real zoom: 1                 // pixels to a unit of the page: a point of a PDF, a pixel of a picture
    property real above: 52               // what the bar on top covers
    property real below: 0
    // Real size: a point is 1/72 inch on this screen, if the screen says how large it is; a pixel of a picture is one of the screen.
    readonly property real density: Screen.pixelDensity * 25.4
    readonly property real hundred: pdf ? (density > 60 && density < 260 ? density : 96) / 72 : 1 / Screen.devicePixelRatio
    readonly property int percent: Math.round(zoom / hundred * 100)
    readonly property real least: hundred * 0.05
    readonly property real most: pdf ? hundred * 64 : hundred * 128
    property var sizes: []
    property var plan: ({ at: [], tops: [], list: [], width: 0, height: 0, lift: 0 })
    property var range: [0, -1]
    property bool awake: true             // false: it is about to go, and its pages go first
    property bool leads: false            // the page is current because it was scrolled to
    property int was: -1                  // the current page before

    readonly property var spread: { const l = Layout.spreads(Layout.count(sizes), two && pdf, cover); return l[Layout.spreadOf(Math.max(0, folio.current), two && pdf, cover)] || [0, 0] }
    function fitFor(list, how) { return Math.max(least, Math.min(most, Layout.fitting(sizes, list, how, width, height - above - below, hundred))) }
    function anchorAt(px, py) {           // what lies under a point of the window, so that it can be put there again
        const i = Layout.pageAt(plan, range, glide.x + px, glide.y + py, true), p = i >= 0 ? plan.at[i] : null
        return p && p.w > 0 ? { i: i, fx: (glide.x + px - p.x) / p.w, fy: (glide.y + py - p.y) / p.h, px: px, py: py } : null
    }
    function middle() { return anchorAt(width / 2, above + (height - above - below) / 2) }
    function replan(anchor) {
        if (!(width > 0 && height > 0)) return
        plan = Layout.lay(sizes, zoom, { width: width, height: height, above: above, below: below }, two && pdf, cover, flowing, folio.current, s => fit ? fitFor([s], fit) : zoom)
        glide.mostX = Math.max(0, plan.width - width)
        glide.mostY = Math.max(0, plan.height - height)
        const p = anchor ? plan.at[anchor.i] : null
        if (aim) { const a = aim; if (p) glide.put(p.x + anchor.fx * p.w - anchor.px, p.y + anchor.fy * p.h - anchor.py); goTo(a.i, a.y); return update() } // on its way to a page, which lies elsewhere now
        if (p && glide.moving) glide.shift(p.x + anchor.fx * p.w - anchor.px - glide.x, p.y + anchor.fy * p.h - anchor.py - glide.y)
        else if (p) glide.put(p.x + anchor.fx * p.w - anchor.px, p.y + anchor.fy * p.h - anchor.py); else if (!glide.moving) glide.put(glide.x, glide.y)
        if (fit && !glide.moving) glide.put(glide.mostX / 2, glide.y) // all lie about the same middle: a wider page elsewhere does not push this one aside
        update()
    }
    function resized() { if (!width || !height) return; const a = middle(); if (fit) zoom = fitFor([spread], fit); replan(a) }
    function setZoom(z, px, py) { const a = px === undefined ? middle() : anchorAt(px, py); zoom = Math.max(least, Math.min(most, z)); replan(a) }
    function zoomTo(z, px, py) {          // on a spring, about a point; equal steps look equal, so it moves in the logarithm
        z = Math.max(least, Math.min(most, z))
        swell.px = px === undefined ? width / 2 : px
        swell.py = py === undefined ? above + (height - above - below) / 2 : py
        swell.on = false
        swell.jump(Math.log2(zoom))
        swell.on = true
        swell.goal = Math.log2(z)
    }
    function zoomBy(factor, px, py) { fit = ""; zoomTo(Math.pow(2, swell.moving ? swell.goal : Math.log2(zoom)) * factor, px, py) }
    function fitTo(how) { fit = how; zoomTo(fitFor([spread], how)) }
    function actual() { fit = ""; zoomTo(hundred) }
    Body { id: swell; property bool on: false; property real px; property real py; size: 60; material: Newton.STEEL; fine: 0.0005; onValueChanged: if (on) stage.setZoom(Math.pow(2, value), px, py) }

    function update() {                   // which pages are there, and which of them is the current one
        range = Layout.seen(plan, glide.y, height)
        const want = {}, free = []
        for (let i = Math.max(0, range[0]); i <= range[1]; ++i) if (plan.at[i]) want[i] = true
        for (let s = 0; s < slots.count; ++s) { const at = slots.get(s).at; if (want[at]) delete want[at]; else free.push(s) }
        for (const i in want) { if (free.length) slots.setProperty(free.pop(), "at", Number(i)); else slots.append({ at: Number(i) }) }
        for (const s of free) slots.setProperty(s, "at", -1)
        if (flowing && !heads.running && plan.tops.length) {
            const y = glide.y + above + (height - above - below) * 0.4, i = Layout.pageAt(plan, range, glide.x + width / 2, y, true)
            if (i >= 0 && i !== folio.current && !(two && Layout.spreadOf(i, two, cover) === Layout.spreadOf(folio.current, two, cover))) { leads = true; folio.current = i; leads = false }
        }
        stage.moved()
    }
    signal moved()
    property var aim: null                // { i, y }: on the way to a page
    Timer { id: heads; interval: 700; onTriggered: { stage.aim = null; stage.update() } } // those that pass by are not the current one
    ListModel { id: slots }

    function goTo(i, y, quick) {          // y: a place on it, in units, if not its top
        if (i < 0 || i >= folio.count) return
        if (folio.current !== i) { leads = true; const before = folio.current; folio.current = i; leads = false; if (!flowing) turnTo(before) }
        if (flowing || y !== undefined) {
            const p = plan.at[i]
            if (!p) return
            heads.restart()
            aim = quick ? null : { i: i, y: y }
            const top = y === undefined ? p.y - above - Layout.GAP : p.y + y * p.z - above - (height - above - below) * 0.25
            if (quick) glide.put(fit ? glide.mostX / 2 : glide.x, top); else glide.glideTo(fit ? glide.mostX / 2 : glide.x, top)
        }
    }
    function reveal(i, box) {             // a place on a page, in units: only if it cannot be seen already
        const p = plan.at[i]
        if (folio.current !== i && !p || !flowing && folio.current !== i) goTo(i)
        const q = plan.at[i]
        if (!q) return
        const x = q.x + box.x * q.z - glide.x, y = q.y + box.y * q.z - glide.y, w = box.width * q.z, h = box.height * q.z
        if (x >= 10 && y >= above + 10 && x + w <= width - 10 && y + h <= height - below - 10) return
        heads.restart()
        glide.glideTo(x < 10 || x + w > width - 10 ? glide.x + x + w / 2 - width / 2 : glide.x, glide.y + y - above - (height - above - below) * 0.35)
    }
    function step(by) {                   // to the next page or picture
        const two_ = two && pdf, list = Layout.spreads(folio.count, two_, cover), s = Layout.spreadOf(folio.current, two_, cover) + by
        if (s < 0 || s >= list.length) { if (!flowing) drift.kick(-by * 700); return false }
        goTo(list[s][0])
        return true
    }
    function turnTo(before) {             // one at a time: the next one comes from its side
        near.restart()
        const from = Layout.spreadOf(before, two && pdf, cover), to = Layout.spreadOf(folio.current, two && pdf, cover)
        if (fit) zoom = fitFor([spread], fit)
        const old = drift.value
        replan(null)
        glide.put(glide.mostX / 2, to < from && glide.mostY > 0 && backwards ? glide.mostY : 0)
        if (Math.abs(to - from) === 1) { drift.jump(old + (to - from) * (width + 40)); drift.goal = 0 } else drift.jump(0)
    }
    property bool backwards: false
    Timer { id: near; interval: 200; onTriggered: { stage.folio.warm(stage.folio.current, 1); if (!stage.flowing) for (const by of [1, -1]) stage.folio.warm(stage.folio.current + by, stage.zoom * stage.dots) } } // what comes next is read already: this one from near, then its neighbours
    Body { id: drift; size: 200; material: Newton.STEEL; fine: 0.4 }

    Connections {
        target: stage.folio
        function onCurrentChanged() { const before = stage.was; stage.was = stage.folio.current; if (stage.leads) return; if (stage.flowing) stage.goTo(stage.folio.current); else stage.turnTo(before) }
        function onLaid() { const a = stage.middle(); stage.sizes = stage.folio.sizes(); if (stage.fit && !stage.flowing) stage.zoom = stage.fitFor([stage.spread], stage.fit); stage.replan(a && a.i < stage.folio.count ? a : null) }
    }
    onWidthChanged: resized()
    onHeightChanged: resized()
    onAboveChanged: resized()
    onBelowChanged: resized()
    onFlowingChanged: { const i = folio.current; if (fit) zoom = fitFor([spread], fit); replan(null); if (flowing) goTo(i, undefined, true); else glide.put(0, 0) }
    onTwoChanged: { const i = folio.current; if (fit) zoom = fitFor([spread], fit); replan(null); if (flowing) goTo(i, undefined, true) }
    onCoverChanged: { if (two) { const i = folio.current; replan(null); if (flowing) goTo(i, undefined, true) } }
    Component.onCompleted: { sizes = folio.sizes(); was = folio.current; resized(); near.start() }

    Glide { id: glide; onXChanged: stage.update(); onYChanged: stage.update() }
    Bench { id: bench; folio: stage.folio; author: stage.space.prefs.author; onWanted: what => stage.space.run(what === "signature" ? "sign" : what) }

    // ---- the pages ---------------------------------------------------------------------------------------------------------------
    readonly property real dots: Screen.devicePixelRatio
    function whole(v) { return Math.round(v * dots) / dots }
    Rectangle { z: -2; anchors.fill: parent; color: stage.look.dark ? "#161618" : stage.pdf ? "#e9e9ec" : "#f4f4f6" }
    Item {
        id: board
        x: stage.whole(-glide.x + drift.value)
        y: stage.whole(-glide.y)
        width: stage.plan.width
        height: stage.plan.height
        Repeater {
            id: pages
            model: stage.awake ? slots : null
            PageView { stage: stage; look: stage.look }
        }
    }
    // Where something is on the board, for what lies over it.
    function boxOf(i, box) { const p = plan.at[i]; return p ? Qt.rect(p.x + box.x * p.z - glide.x, p.y + box.y * p.z - glide.y, box.width * p.z, box.height * p.z) : Qt.rect(0, 0, 0, 0) }

    // ---- hands ---------------------------------------------------------------------------------------------------------------------
    property bool spaced: false           // the space bar is down: the hand pushes the page
    property string pointer: ""           // what the bench says about the place under it
    property var link: null
    property point spot: Qt.point(width / 2, height / 2)
    property bool inside: false
    readonly property bool handy: spaced || bench.tool === "hand"
    function unitAt(px, py, near) {       // { i, leaf, x, y } on a page, in units
        const i = Layout.pageAt(plan, range, glide.x + px - drift.value, glide.y + py, near), p = i >= 0 ? plan.at[i] : null
        return p && !p.aside ? { i: i, leaf: folio.leafAt(i), x: (glide.x + px - p.x) / p.z, y: (glide.y + py - p.y) / p.z, unit: 1 / p.z } : null
    }
    function unitOn(leaf, px, py) { const i = folio.indexOf(leaf), p = plan.at[i]; return p ? { i: i, leaf: leaf, x: (glide.x + px - p.x) / p.z, y: (glide.y + py - p.y) / p.z, unit: 1 / p.z } : null }
    property var linksOf: ({})
    function linkAt(u) {
        if (!u || !pdf) return null
        const key = u.leaf + ":" + folio.revOf(u.leaf)
        if (!linksOf[key]) linksOf[key] = folio.links(u.leaf)
        return linksOf[key].find(k => u.x >= k.x && u.x <= k.x + k.width && u.y >= k.y && u.y <= k.y + k.height) || null
    }
    function holds(m) { return (m & Qt.ShiftModifier ? 1 : 0) | (m & Qt.AltModifier ? 2 : 0) | (m & (Qt.ControlModifier | Qt.MetaModifier) ? 4 : 0) }

    MouseArea {
        id: hand
        z: -1                             // under the pages: a field, a frame or a text on them comes first
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton | Qt.MiddleButton
        property string act: ""
        property var at: null             // where it was pressed, on its page
        property point from
        property point last
        property bool went: false
        property int clicks: 0
        property double when: 0
        property var over: null           // a link under the press
        cursorShape: {
            if (act === "pan") return Qt.ClosedHandCursor
            if (stage.handy) return Qt.OpenHandCursor
            if (stage.space.loupe) return Qt.BlankCursor
            if (stage.space.picking || stage.pointer === "cross") return Qt.CrossCursor
            if (stage.link) return Qt.PointingHandCursor
            return { text: Qt.IBeamCursor, move: Qt.SizeAllCursor, size: Qt.SizeFDiagCursor, turn: Qt.PointingHandCursor, point: Qt.PointingHandCursor }[stage.pointer] || Qt.ArrowCursor
        }
        onPressed: m => {
            stage.forceActiveFocus()
            stage.hold()
            const near = Math.hypot(m.x - from.x, m.y - from.y) < 5
            clicks = near && Date.now() - when < Application.styleHints.mouseDoubleClickInterval ? clicks % 3 + 1 : 1
            when = Date.now()
            from = last = Qt.point(m.x, m.y)
            went = false
            over = null
            at = stage.unitAt(m.x, m.y, false)
            if (m.button === Qt.RightButton) {
                act = ""
                const u = at, over_ = u ? stage.bench.over(u.leaf, u.x, u.y, u.unit) : ""
                if (u && over_ === "move" && !(stage.bench.leaf === u.leaf && stage.bench.chosen > 1)) { stage.bench.press(u.leaf, u.x, u.y, u.unit, 0, 1); stage.bench.release(u.leaf, u.x, u.y, u.unit, 0) }
                if (u && stage.folio.current !== u.i && stage.flowing) { stage.leads = true; stage.folio.current = u.i; stage.leads = false }
                stage.space.context(stage.mapToItem(null, m.x, m.y), u, over_, stage.linkAt(u))
                return
            }
            if (m.button === Qt.MiddleButton || stage.handy) { act = "pan"; return }
            if (stage.space.picking) { act = "pick"; stage.pick(m.x, m.y, true); return }
            if (stage.space.loupe) { act = ""; return }
            const u = at || (stage.bench.tool === "" ? null : stage.unitAt(m.x, m.y, true))
            if (!u) { stage.bench.letGo(); stage.bench.noText(); act = "pan"; return }
            if (stage.flowing && stage.folio.current !== u.i) { stage.leads = true; stage.folio.current = u.i; stage.leads = false }
            over = stage.bench.tool === "" && clicks === 1 ? stage.linkAt(u) : null
            const did = stage.bench.press(u.leaf, u.x, u.y, u.unit, stage.holds(m.modifiers), clicks)
            at = u
            act = did === "" ? "pan" : did === "click" || did === "edit" ? "" : did
            if (did === "" && clicks === 2 && !stage.space.marking) stage.zoomed(m.x, m.y)
        }
        onPositionChanged: m => {
            stage.spot = Qt.point(m.x, m.y)
            if (!pressed) return stage.hover(m.x, m.y)
            if (Math.hypot(m.x - from.x, m.y - from.y) > 4) went = true
            if (act === "pan") {
                if (went) { glide.follow(last.x - m.x, last.y - m.y); last = Qt.point(m.x, m.y) }
            } else if (act === "pick") stage.pick(m.x, m.y, true)
            else if (act !== "" && at) {
                const u = act === "words" ? stage.unitAt(m.x, m.y, true) : stage.unitOn(at.leaf, m.x, m.y)
                if (u) stage.bench.drag(u.leaf, u.x, u.y, u.unit, stage.holds(m.modifiers))
                rim.running = went && (m.y < stage.above + 24 || m.y > height - 24 || m.x < 24 || m.x > width - 24) && (glide.mostX > 0 || glide.mostY > 0)
            }
        }
        onReleased: m => {
            rim.stop()
            const did = act
            act = ""
            if (did === "pan") { if (went) glide.letGo(); else if (over) stage.follow(over); return }
            if (did === "pick") { stage.pick(m.x, m.y, false); return }
            if (did === "" || !at) return
            const u = did === "words" ? stage.unitAt(m.x, m.y, true) : stage.unitOn(at.leaf, m.x, m.y)
            if (u) stage.bench.release(u.leaf, u.x, u.y, u.unit, stage.holds(m.modifiers))
            if (over && !went) { stage.bench.noText(); stage.follow(over) }
            stage.hover(m.x, m.y)
        }
        onCanceled: { rim.stop(); act = ""; stage.bench.cancel() }
        onExited: { stage.inside = false; stage.pointer = ""; stage.link = null }
        onEntered: stage.inside = true
        FrameAnimation {                  // a hand at the edge pulls the page along
            id: rim
            onTriggered: {
                const m = stage.spot, dt = Math.min(rim.frameTime, 0.05), pull = (v, low, high) => v < low ? (v - low) * 14 : v > high ? (v - high) * 14 : 0
                glide.put(glide.x + pull(m.x, 24, hand.width - 24) * dt, glide.y + pull(m.y, stage.above + 24, hand.height - 24) * dt)
                const u = hand.act === "words" ? stage.unitAt(m.x, m.y, true) : hand.at ? stage.unitOn(hand.at.leaf, m.x, m.y) : null
                if (u) stage.bench.drag(u.leaf, u.x, u.y, u.unit, 0)
            }
        }
    }
    function hold() { glide.stop(); swell.on = false; aim = null; heads.stop() } // a hand is laid on it
    function hover(px, py) {
        inside = true
        const u = unitAt(px, py, false)
        if (space.picking) return pick(px, py, false, true)
        pointer = u ? bench.over(u.leaf, u.x, u.y, u.unit) : bench.tool && bench.tool !== "hand" ? "cross" : ""
        link = bench.tool === "" && pointer !== "move" && pointer !== "size" ? linkAt(u) : null
        if (bench.busy && u) bench.follow(u.leaf, u.x, u.y, u.unit)
    }
    function follow(k) { if (k.url) space.openLink(k.url); else { const t = folio.target(k.page, k.to); if (t.index >= 0) { space.leaveMark(); goTo(t.index, t.y > 0 ? t.y : undefined) } } }
    function zoomed(px, py) {             // two clicks: near, and all of it again
        if (Math.abs(zoom - fitFor([spread], pdf ? "width" : "auto")) > zoom * 0.02) fitTo(pdf ? "width" : "auto")
        else zoomBy(pdf ? 2 : Math.max(2, hundred / zoom), px, py)
    }
    function pageOf(i) { for (let s = 0; s < pages.count; ++s) if (pages.itemAt(s).at === i) return pages.itemAt(s); return null } // qmllint disable
    function pick(px, py, keeps, quiet) { const u = unitAt(px, py, false), c = u ? pageOf(u.i).colourAt(u.x, u.y) : null; space.picked(c && c.colour ? c.colour : null, keeps === true, quiet === true) }

    // ---- wheels and fingers ------------------------------------------------------------------------------------------------------------
    property bool swiping: false
    WheelHandler {
        target: null
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        orientation: Qt.Vertical | Qt.Horizontal
        onWheel: e => {
            const at = Qt.point(e.x, e.y)
            if (e.modifiers & (Qt.ControlModifier | Qt.MetaModifier)) { // larger and smaller about the pointer
                const by = e.pixelDelta.y ? e.pixelDelta.y / 200 : e.angleDelta.y / 480
                stage.fit = ""
                if (e.pixelDelta.y) { swell.on = false; stage.setZoom(stage.zoom * Math.pow(2, by), at.x, at.y) } else stage.zoomBy(Math.pow(2, by), at.x, at.y)
                return
            }
            if (stage.space.loupe && !e.pixelDelta.y && !e.pixelDelta.x) { stage.space.power = Math.max(1.25, Math.min(8, stage.space.power * Math.pow(2, e.angleDelta.y / 600))); return }
            const fine = e.pixelDelta.x !== 0 || e.pixelDelta.y !== 0
            if (stage.aim) { stage.aim = null; heads.stop() }
            if (e.phase === Qt.ScrollEnd) return stage.letGo()
            if (fine && e.phase !== Qt.ScrollMomentum) {
                stage.drag2(-e.pixelDelta.x, -e.pixelDelta.y)
                late.restart()
            } else if (!fine) {           // a wheel gives a push for each notch
                const sideways = e.modifiers & Qt.ShiftModifier, dx = sideways ? e.angleDelta.y : e.angleDelta.x, dy = sideways ? 0 : e.angleDelta.y
                if (!stage.flowing && dy && (glide.mostY === 0 || dy > 0 && glide.y <= 0 || dy < 0 && glide.y >= glide.mostY)) { if (!calm.running) { calm.start(); stage.backwards = dy > 0; stage.step(dy > 0 ? -1 : 1); stage.backwards = false } return }
                glide.push(Math.max(-9000, Math.min(9000, glide.vx - dx / 120 * 620)), Math.max(-9000, Math.min(9000, (Math.sign(glide.vy) === -Math.sign(dy) ? glide.vy : 0) - dy / 120 * 620)))
            }
        }
    }
    Timer { id: calm; interval: 160 }
    Timer { id: late; interval: 90; onTriggered: stage.letGo() }
    property real flung: 0
    function drag2(dx, dy) {              // two fingers: the page, or from one picture to the next
        if (!flowing && glide.mostX === 0 && (swiping || Math.abs(dx) > Math.abs(dy) * 1.5)) {
            swiping = true
            const n = drift.value - dx, first = folio.current === 0 && n > 0, last = folio.current >= folio.count - spread[1] && n < 0
            drift.jump(first || last ? drift.value - dx / Math.pow(1 + Math.abs(drift.value) / 60, 2) : n)
            flung = flung * 0.7 - dx * 0.3
        } else glide.follow(dx, dy)
    }
    function letGo() {
        late.stop()
        if (swiping) {
            swiping = false
            const go = Math.abs(drift.value) > width * 0.25 || Math.abs(flung) > 9
            const by = drift.value < 0 ? 1 : -1
            const can = by > 0 ? folio.current < folio.count - spread[1] : folio.current > 0
            flung = 0
            if (go && can) step(by); else drift.goal = 0
            return
        }
        if (!flowing && (glide.y < -70 || glide.y > glide.mostY + 70)) { const by = glide.y < 0 ? -1 : 1; if (by > 0 ? folio.current < folio.count - spread[1] : folio.current > 0) { glide.stop(); backwards = by < 0; step(by); backwards = false; return } }
        glide.letGo()
    }
    PinchHandler {
        id: pinch
        target: null
        property real turned: 0
        onActiveChanged: { if (active) { stage.hold(); stage.fit = "" } else if (Math.abs(turned) > 40) stage.space.run(turned > 0 ? "rotate:1" : "rotate:-1"); turned = 0 }
        onScaleChanged: delta => { if (active) stage.setZoom(stage.zoom * delta, centroid.position.x, centroid.position.y) }
        onRotationChanged: delta => turned += delta
        onTranslationChanged: delta => { if (active) glide.put(glide.x - delta.x, glide.y - delta.y) }
    }

    // ---- keys --------------------------------------------------------------------------------------------------------------------------
    Keys.onPressed: e => {
        const page = (height - above - below) * 0.9, shift = e.modifiers & Qt.ShiftModifier
        if (e.modifiers & (Qt.ControlModifier | Qt.MetaModifier | Qt.AltModifier)) return
        const arrow = { [Qt.Key_Left]: [-1, 0], [Qt.Key_Right]: [1, 0], [Qt.Key_Up]: [0, -1], [Qt.Key_Down]: [0, 1] }[e.key]
        e.accepted = true
        if (arrow && bench.chosen > 0) bench.nudge(arrow[0] * (shift ? 10 : 1), arrow[1] * (shift ? 10 : 1))
        else if (arrow && arrow[0] && glide.mostX === 0) step(arrow[0])
        else if (arrow && arrow[1] && (!flowing && glide.mostY === 0)) step(arrow[1])
        else if (arrow) glide.push((e.isAutoRepeat ? 900 : 760) * arrow[0], (e.isAutoRepeat ? 900 : 760) * arrow[1])
        else if (e.key === Qt.Key_PageDown) { if (flowing && glide.mostY > 0) glide.glideTo(glide.x, glide.y + page); else step(1) }
        else if (e.key === Qt.Key_PageUp) { if (flowing && glide.mostY > 0) glide.glideTo(glide.x, glide.y - page); else step(-1) }
        else if (e.key === Qt.Key_Home) goTo(0)
        else if (e.key === Qt.Key_End) { if (flowing) { heads.restart(); glide.glideTo(glide.x, glide.mostY) } else goTo(folio.count - 1) }
        else if (e.key === Qt.Key_Space) { if (!e.isAutoRepeat) { spaced = true; spaces = Date.now() } }
        else if (e.key === Qt.Key_Escape) space.stepOut()
        else if ((e.key === Qt.Key_Backspace || e.key === Qt.Key_Delete) && bench.chosen > 0) bench.remove()
        else if ((e.key === Qt.Key_Backspace || e.key === Qt.Key_Delete) && bench.area.kind !== undefined || (e.key === Qt.Key_Backspace || e.key === Qt.Key_Delete) && bench.area.seed !== undefined) space.run("erase")
        else if ((e.key === Qt.Key_Return || e.key === Qt.Key_Enter) && bench.chosen === 1) bench.edit()
        else if (e.key === Qt.Key_QuoteLeft) space.run("loupe")
        else e.accepted = false
    }
    property double spaces: 0
    Keys.onReleased: e => {               // a short press goes on a page, a long one was the hand
        if (e.key !== Qt.Key_Space || e.isAutoRepeat) return
        e.accepted = true
        const short_ = Date.now() - spaces < 250 && !hand.pressed
        spaced = false
        if (!short_) return
        const page = (height - above - below) * 0.9, by = e.modifiers & Qt.ShiftModifier ? -1 : 1
        if (glide.mostY > 0 && (by > 0 ? glide.y < glide.mostY - 2 : glide.y > 2)) glide.glideTo(glide.x, glide.y + by * page); else step(by)
    }

    // ---- the glass ---------------------------------------------------------------------------------------------------------------------
    Loader {
        active: stage.space.loupe && stage.inside && stage.visible
        sourceComponent: LoupeItem {
            readonly property var u: { stage.zoom; stage.glide.y; stage.glide.x; return stage.unitAt(stage.spot.x, stage.spot.y, true) }
            width: 236
            height: 236
            x: Math.round(stage.spot.x - width / 2)
            y: Math.round(stage.spot.y - height / 2)
            folio: stage.folio
            leaf: u ? u.leaf : 0
            at: u ? Qt.point(u.x, u.y) : Qt.point(0, 0)
            zoom: u ? 1 / u.unit : 1
            power: stage.space.power
        }
    }
}
