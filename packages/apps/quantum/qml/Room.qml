import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner
import "actions.js" as Actions
import "themes.js" as Themes

// All that is inside a window: the bar with the tabs, the tabs with their panes, the strip below, and what is laid over
// them. It is apart from the window so that it can be drawn without one.
Item {
    id: room
    required property var app
    property var window: null
    property bool active: true
    property bool full: false
    property bool drop: false
    signal empty()                        // the last tab is gone
    signal closeWanted(bool sure)
    signal zoom(bool full)
    signal moved()

    readonly property var settings: app.settings.all
    readonly property var theme: Themes.find(settings.theme, desk.dark)
    readonly property bool dark: Themes.isDark(theme)
    readonly property Look look: Look { dark: room.dark; accent: desk.accent; solid: desk.solid }
    readonly property Look sheetLook: Look { dark: room.dark; accent: desk.accent; solid: desk.solid; ground: whole }
    readonly property real rim: inGlass ? Corner.RIM : 0 // as in every window of dynOS (AppFrame)
    readonly property real corner: full ? 0 : Corner.inside(Corner.ofWindow(Math.min(width, height)), rim)
    readonly property real pad: Corner.PAD // as far from the edge as words are in every app
    readonly property real barHeight: Corner.BAR

    // The window is of glass and the terminal a sheet in it, unless the colours are dark on a light desktop or the other way round: the glass has the desktop's.
    property bool glass: false
    readonly property bool inGlass: glass && dark === desk.dark
    readonly property Item page: paper
    readonly property rect solidPart: settings.clear > 0 ? Qt.rect(0, 0, 0, 0) : inGlass ? Qt.rect(paper.x, paper.y + Math.ceil(corner), paper.width, Math.max(0, paper.height - 2 * Math.ceil(corner))) : Qt.rect(0, 0, width, height)

    property list<Tab> tabs
    property int current: 0
    readonly property Tab tab: tabs[current] ?? null
    readonly property TermPane pane: tab ? tab.active : null
    readonly property string title: tab ? tab.title : "Quantum"
    readonly property string heading: {   // of a window with one tab: where, what runs, and how many columns and rows
        const s = pane ? pane.session : null
        if (!s) return title
        const what = s.program || s.shell, grid = pane.term.grid
        return [tab.name || (s.title === s.program || s.title === s.shell ? s.place : s.title), what, grid.width + "×" + grid.height].filter(w => w).join(" — ")
    }
    property var servers: []
    readonly property bool menusAway: host.menus && window !== null // the desktop shows the menus

    // ---- tabs ----------------------------------------------------------------------------------------------
    Component { id: tabMaker; Tab {} }

    function begin(state) {
        if (tabs.length) return
        const all = state && state.tabs && state.tabs.length ? state.tabs : [{ tree: { folder: "", greets: app.settings.all.greets } }]
        all.forEach(t => addTab(t))
        current = state ? Math.max(0, Math.min(tabs.length - 1, state.current || 0)) : 0
        focusPane()
    }
    function addTab(what, at) {
        const t = tabMaker.createObject(body, { room: room, name: what.name || "", profile: what.profile || "" })
        t.begin(what.tree)
        const next = Array.from(tabs)
        next.splice(at === undefined ? next.length : at, 0, t)
        tabs = next
        return t
    }
    function newTab(what) {
        current = tabs.indexOf(addTab(Object.assign({ tree: { folder: here() } }, what), current + 1))
        focusPane()
        app.save()
    }
    function here() { return pane && pane.session ? pane.session.here() : "" }
    function removeTab(t, keep) {         // keep: it goes on living in another window
        const at = tabs.indexOf(t)
        if (at < 0) return
        if (!keep) app.closed = app.closed.concat([t.describe()]).slice(-20)
        tabs = Array.from(tabs).filter(o => o !== t)
        current = Math.max(0, Math.min(tabs.length - 1, at < current ? current - 1 : current))
        t.leave()
        app.save()
        tabs.length ? focusPane() : empty()
    }
    function tearOff(t) {
        if (!t || tabs.length < 2) return // before the shells are taken out of their panes: the last tab keeps them
        const state = t.describe(true)
        removeTab(t, true)
        app.open({ tabs: [state], current: 0 })
    }
    function moveTab(from, to) {
        const mine = tab, next = Array.from(tabs)
        next.splice(to, 0, next.splice(from, 1)[0])
        tabs = next
        current = next.indexOf(mine)
        app.save()
    }
    function leave() { Array.from(tabs).forEach(t => t.leave()); tabs = [] }
    function describe() { return { tabs: Array.from(tabs).map(t => t.describe()), current: current } }
    function busy() { return Array.from(tabs).reduce((all, t) => all.concat(t.busy()), []) }
    function focusPane() { if (pane) pane.take() }
    function show(id) {                   // of a notification
        const at = Array.from(tabs).findIndex(t => t.has(id))
        if (at < 0) return
        current = at
        tab.activate(id)
        if (window) window.requestActivate()
    }
    function closeOthers() {
        const all = Array.from(tabs).filter(t => t !== tab), names = all.reduce((some, t) => some.concat(t.busy()), [])
        const go = () => all.forEach(t => removeTab(t))
        if (!names.length) return go()
        ask.put({ title: names.length > 1 ? names.length + " programs still run" : "“" + names[0] + "” still runs", yes: "Close", danger: true, then: go })
    }
    function askToClose() {
        const names = busy()
        ask.put({ title: names.length > 1 ? names.length + " programs still run" : "“" + names[0] + "” still runs", yes: "Close", danger: true, then: () => room.closeWanted(true) })
    }
    onCurrentChanged: { app.save(); Qt.callLater(() => { focusPane(); find.look_() }) } // once it is seen

    // ---- what can be done -------------------------------------------------------------------------------------
    readonly property var menus: Actions.menus({
        profiles: Object.keys(app.settings.profiles), servers: servers, closed: app.closed.length > 0, panes: tab ? tab.count : 0, tabs: Array.from(tabs).map(t => t.title), current: current,
        selected: pane ? pane.term.selected !== "" : false, together: tab ? tab.together : false, zoomed: tab ? tab.zoomed : false, full: full,
        themes: Themes.names(), theme: settings.theme, strip: settings.strip, warmth: settings.warmth })
    readonly property var actions: Actions.flat(menus)

    function size(by) {
        const store = app.settings, name = tab ? tab.profile : "", now = store.forProfile(name).size
        const next = Math.max(8, Math.min(40, by ? now + by : store.plain.size))
        store.profiles[name] ? store.saveProfile(name, Object.assign({}, store.profiles[name], { size: next })) : store.set("size", next)
    }
    function keepProfile() {              // how things look now, where one is, and what was started
        const s = app.settings.forProfile(tab.profile), what = { folder: here(), command: pane.command }
        for (const name of ["family", "size", "spacing", "theme", "shape", "blink"]) what[name] = s[name]
        ask.put({ title: "Name of the profile", field: tab.profile || pane.session.title, yes: "Save", then: name => { if (name.trim()) { app.settings.saveProfile(name.trim(), what); tab.profile = name.trim() } } })
    }
    function run(id, value) {
        const set = (name, v) => app.settings.set(name, v), t = pane ? pane.term : null
        switch (id) {
        case "window": return void app.open({ tabs: [{ tree: { folder: here(), greets: app.settings.all.greets } }], current: 0 })
        case "tab": return newTab({})
        case "profile": { const p = app.settings.profiles[value] || {}; return newTab({ profile: value, tree: { folder: p.folder || here(), command: p.command || [] } }) }
        case "server": return newTab({ tree: { folder: here(), command: ["ssh", value] } })
        case "reopen": { const c = app.closed; if (c.length) { app.closed = c.slice(0, -1); newTab(c[c.length - 1]) } return }
        case "right": return tab.split(true)
        case "down": return tab.split(false)
        case "rename": return ask.put({ title: "Name of the tab", field: tab.title, yes: "Rename", then: name => tab.name = name.trim() })
        case "close": return tab.close(pane)
        case "closeWindow": return closeWanted(false)
        case "closeOthers": return closeOthers()
        case "ownWindow": return tearOff(tab)
        case "copy": return t.copy(false)
        case "copyColours": return t.copy(true)
        case "paste": return pane.paste(desk.pasted())
        case "all": return t.selectAll()
        case "find": case "seek": return find.begin() // it begins with what is selected
        case "next": return find.step(-1)
        case "previous": return find.step(1)
        case "clear": return pane.clear()
        case "together": tab.together = !tab.together; return
        case "settings": return sheet.show()
        case "bigger": return size(1)
        case "smaller": return size(-1)
        case "actual": return size(0)
        case "promptUp": return pane.glide(t.prompt(-1))
        case "promptDown": return pane.glide(t.prompt(1))
        case "lastOutput": { const c = pane.session.commands()[0]; if (c) t.selectOutput(c.line); return }
        case "theme": return set("theme", value)
        case "strip": return set("strip", !settings.strip)
        case "warmth": return set("warmth", !settings.warmth)
        case "palette": case "palette2": return palette.begin()
        case "minimize": return desk.minimize()
        case "full": return zoom(true)
        case "zoom": return zoom(false)
        case "zoomPane": return tab.zoom()
        case "equal": return tab.equal()
        case "nextPane": return tab.step(1)
        case "previousPane": return tab.step(-1)
        case "left": return tab.look_(-1, 0)
        case "rightOf": return tab.look_(1, 0)
        case "up": return tab.look_(0, -1)
        case "below": return tab.look_(0, 1)
        case "show": current = value; return
        case "nextTab": current = (current + 1) % tabs.length; return
        case "previousTab": current = (current + tabs.length - 1) % tabs.length; return
        }
    }
    Instantiator {
        model: Actions.KEYED
        Shortcut {
            required property var modelData
            readonly property var now: room.actions.find(a => a.key === modelData.key)
            enabled: now !== undefined && !now.off && !ask.there && !sheet.there
            sequences: [host.keys(modelData.key)].concat(Actions.ALSO[modelData.id] ? [host.keys(Actions.ALSO[modelData.id])] : [])
            onActivated: room.run(now.id, now.value)
        }
    }

    // ---- what is seen --------------------------------------------------------------------------------------------
    Item {
        id: back
        anchors.fill: parent
        Rectangle { visible: !room.inGlass; width: parent.width; height: room.barHeight; color: Qt.alpha(room.theme.ground, room.glass ? 1 : 1 - room.settings.clear) }
        Item {
            id: paper
            x: room.rim
            y: room.barHeight
            width: Math.max(0, parent.width - 2 * room.rim)
            height: Math.max(0, parent.height - y - room.rim)
            Rectangle { anchors.fill: parent; color: Qt.alpha(room.theme.ground, 1 - room.settings.clear) }
            Item { id: body; clip: true; anchors { fill: parent; bottomMargin: strip.visible ? strip.height : 0 } }
            StatusStrip {
                id: strip
                visible: room.settings.strip && room.height > 230
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                height: Corner.STRIP
                look: room.look
                pane: room.pane
                together: room.tab ? room.tab.together : false
                inset: Corner.PAD
            }
        }
    }
    GlassGround { id: whole; of: back; live: menu.there || find.there || palette.there || ask.there || sheet.there }

    Item {
        id: bar
        width: parent.width
        height: room.barHeight
        DragHandler { target: null; onActiveChanged: if (active) room.moved() }
        TapHandler { onDoubleTapped: room.zoom(false) }
        TrafficLights {
            id: lights
            visible: !room.drop
            x: Corner.SIDE
            anchors.verticalCenter: parent.verticalCenter
            active: room.active
            full: room.full
            onClose: room.closeWanted(false)
            onMinimize: desk.minimize()
            onZoom: f => room.zoom(f)
        }
        TabStrip {
            anchors { left: lights.visible ? lights.right : parent.left; right: tools.left; leftMargin: lights.visible ? Corner.SIDE : 16; rightMargin: 10; top: parent.top; bottom: parent.bottom }
            room: room
            middle: room.width / 2 - x
        }
        Row {
            id: tools
            anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter }
            GlassButton { visible: room.tabs.length > 1; flat: true; look: room.look; glyph: "plus"; hint: "New Tab"; activeFocusOnTab: false; onClicked: room.run("tab") }
            GlassButton {
                id: more
                visible: !room.menusAway
                flat: true
                look: room.look
                glyph: "ellipsis"
                hint: "Menu"
                activeFocusOnTab: false
                onClicked: { room.servers = host.servers(); menu.put(more.mapToItem(room, more.width, more.height + 4), room.width < 420 ? Actions.inOne(room.menus) : room.menus, true) }
            }
        }
    }

    FindBar { id: find; room: room; look: room.sheetLook; anchors { right: parent.right; rightMargin: 14; top: parent.top; topMargin: room.barHeight + 2 } }

    Shield { anchors.fill: parent; visible: menu.open; onTouched: menu.shut() }
    MenuSheet {
        id: menu
        look: room.sheetLook
        leftwards: true
        most: room.height - 20
        width: implicitWidth
        height: implicitHeight
        property point at
        property bool hangs: false        // its right edge is at the place, not its left one
        x: Math.max(8, Math.min(room.width - width - 8, hangs ? at.x - width : at.x))
        y: Math.max(8, Math.min(room.height - height - 8, at.y))
        function put(where, list, right) {
            at = where
            hangs = right === true
            leftwards = hangs
            items = list
            open = true
        }
        function shut() { open = false; room.focusPane() }
        onClosed: shut()
        onChosen: item => { shut(); item.act ? item.act() : room.run(item.id, item.value) }
    }
    Commands { id: palette; room: room; look: room.sheetLook }
    Ask { id: ask; room: room; look: room.sheetLook }
    SettingsSheet { id: sheet; room: room; look: room.sheetLook }
    property alias menu: menu
    property alias ask: ask
    property alias find: find
    property alias palette: palette
}
