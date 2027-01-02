import QtQuick
import Qt.labs.folderlistmodel
import Quickshell
import Quickshell.Io
import "../dock/Stack.js" as Files
import "../ground/Ground.js" as Ground
import "../ground/Piles.js" as Piles

// The folder "Desktop": what is in it, where each file lies on the screen, and what can be done with them. Vault does the
// work (org.dynos.Vault, Do), so there is progress in the Dock, and a question when two files have the same name.
Item {
    id: lying
    required property var desk
    readonly property var prefs: desk.settings.kept
    readonly property string folder: desk.settings.home + "/Desktop"
    readonly property bool ready: desk.settings.ready !== false && listed && placesRead && (wanted !== "tag" || tagged) // the folder, the places and what the piles need
    property bool listed: false
    property bool placesRead: false
    readonly property var files: disks.all.filter(d => d.disk !== "disk" || prefs.desktopDisks).concat(mine) // the disks first, as on a Mac
    property var mine: []                 // what is in the folder
    property var places: ({})
    property string awaited: ""           // a folder that was just made: it gets its name next
    signal naming(string name)

    Drives { id: disks; tells: lying.prefs.driveTells === true; onOpened: path => lying.desk.apps.run(["dynos-vault", path]) }
    FolderListModel {
        id: all
        folder: "file://" + lying.folder.split("/").map(encodeURIComponent).join("/")
        showDirs: true
        showDotAndDotDot: false
        function read() {
            if (status !== FolderListModel.Ready || !lying.datesRead) return
            const files = []
            for (let i = 0; i < count; ++i) files.push(Object.assign(Files.fileOf(get(i, "fileName"), get(i, "fileUrl"), get(i, "filePath"), get(i, "fileIsDir"), new Date(get(i, "fileModified")).getTime()), { size: get(i, "fileIsDir") ? 0 : get(i, "fileSize") }))
            lying.date(files)
            for (const f of files) Object.assign(f, { added: lying.dates[f.name], tags: lying.tags[f.path] || [] })
            lying.mine = Files.sorted(files, lying.prefs.desktopSort || "name")
            lying.listed = true
            lying.mark()
            const wanted = lying.awaited
            if (wanted && files.some(f => f.name === wanted)) { lying.awaited = ""; Qt.callLater(() => lying.naming(wanted)) }
        }
        onStatusChanged: read()
        onCountChanged: Qt.callLater(read)
        onDataChanged: Qt.callLater(read)
    }
    Connections { target: lying.prefs; function onDesktopSortChanged() { all.read() } }

    FileView {
        id: book
        path: lying.desk.settings.state + "/desktop-files.json"
        printErrors: false
        atomicWrites: true
        onLoaded: { try { lying.places = JSON.parse(text()) || {} } catch (e) {} lying.placesRead = true }
        onLoadFailed: lying.placesRead = true
    }
    // Apps save by putting a new file in the place of the old one, so a name that is gone for a moment keeps its place.
    function place(now) {
        const next = Object.assign({}, places, now), gone = Object.keys(next).filter(n => !now[n] && !Piles.isPile(n))
        if (gone.length > 300) for (const n of gone.slice(0, gone.length - 300)) delete next[n]
        places = next
        book.setText(JSON.stringify(next))
    }
    function pin(now) {                   // piles that stay where they were put; null: no longer
        const next = Object.assign({}, places, now)
        for (const n in now) if (!now[n]) delete next[n]
        places = next
        book.setText(JSON.stringify(next))
    }
    function carry(now) { prefs.desktopSort = ""; place(now) } // whoever moves one by hand wants them where they are

    // ---- what the piles are made of ------------------------------------------------------------------------------------------
    readonly property string wanted: !prefs.desktopStacks ? "" : Piles.WAYS.some(w => w[0] === prefs.desktopStacksBy) ? prefs.desktopStacksBy : "kind"
    property string stacks: ""            // the same, but only when all is known that it needs
    property var dates: ({})              // when each file came here, see Piles.datesOf
    property var gone: ({})
    property bool datesRead: false
    property var tags: ({})               // { path: tags }
    property bool tagged: false
    property real today: Piles.dayOf(Date.now())
    onWantedChanged: arrange()
    Component.onCompleted: arrange()
    function arrange() { if (wanted === "tag") { tagged = false; mark() } else stacks = wanted; day() }
    function date(files) {
        const now = Piles.datesOf(files, mine, dates, gone, listed, Date.now()), text = JSON.stringify(now.dates)
        gone = now.left
        if (text !== JSON.stringify(dates)) diary.setText(text)
        dates = now.dates
    }
    FileView {
        id: diary
        path: lying.desk.settings.state + "/desktop-dates.json"
        printErrors: false
        atomicWrites: true
        onLoaded: { try { lying.dates = JSON.parse(text()) || {} } catch (e) {} lying.datesRead = true; all.read() }
        onLoadFailed: { lying.datesRead = true; all.read() }
    }
    function mark() {                     // the tags of all files, as Vault writes them
        if (wanted !== "tag" || !listed) return
        marks.cut = marks.running         // as below: half an answer is none
        if (mine.length) marks.exec(["getfattr", "-e", "text", "-n", "user.xdg.tags", "--absolute-names", "--"].concat(mine.map(f => f.path))); else marked({})
    }
    function marked(now) {
        if (JSON.stringify(now) !== JSON.stringify(tags)) { tags = now; mine = mine.map(f => Object.assign({}, f, { tags: now[f.path] || [] })) }
        tagged = true
        stacks = wanted
    }
    Process {
        id: marks
        property bool cut: false
        stdout: StdioCollector { onStreamFinished: { if (marks.cut) marks.cut = false; else if (lying.wanted === "tag") lying.marked(Piles.tagsOf(text)) } }
    }
    // A day ends at midnight, and after a sleep of the computer it may be another one at once.
    function day() {
        const now = Date.now(), begun = Piles.dayOf(now)
        if (begun !== today) today = begun
        midnight.interval = Math.min(3600000, Piles.dayOf(now, -1) - now + 500)
        if (wanted === "added" || wanted === "modified") midnight.restart(); else midnight.stop()
    }
    Timer { id: midnight; onTriggered: lying.day() }

    function vault(what, uris) { Quickshell.execDetached(["gdbus", "call", "--session", "--dest", "org.freedesktop.FileManager1", "--object-path", "/org/freedesktop/FileManager1", "--method", "org.freedesktop.FileManager1." + what, JSON.stringify(uris), ""]) }
    function order(verb, what, into, names) { Quickshell.execDetached(["gdbus", "call", "--session", "--dest", "org.dynos.Vault", "--object-path", "/org/dynos/Vault", "--method", "org.dynos.Vault.Do", verb, JSON.stringify(what), into, JSON.stringify(names || [])]) }

    function open(some, all) {
        for (const f of all ? some : some.slice(0, 20)) if (f.folder && !f.path.endsWith(".app")) desk.apps.run(["dynos-vault", f.path]); else desk.apps.run(["xdg-open", f.path])
    }
    function rename(file, name) {
        if (places[file.name]) place(Object.assign({}, places, { [name]: places[file.name] }))
        if (dates[file.name]) dates = Object.assign({}, dates, { [name]: dates[file.name] })
        order("rename", [file.path], "", [name])
    }
    function take(urls, into) { order("take", urls, into || folder) }
    function act(what, some) {
        if (what === "eject" || what === "trash") for (const f of some) if (f.disk) disks.eject(f)
        if (what === "trash" || what === "duplicate") some = some.filter(f => !f.disk)
        if (what === "undo" || what === "redo") return order(what, [], "")
        if (what === "eject" || !some.length && !["paste", "folder"].includes(what)) return
        const paths = some.map(f => f.path)
        if (what === "copy") Quickshell.execDetached(["wl-copy", "--type", "text/uri-list", some.map(f => f.url + "\r\n").join("")])
        else if (what === "paste") paste.running = true
        else if (what === "info") vault("ShowItemProperties", some.map(f => f.url))
        else if (what === "show") vault("ShowItems", some.map(f => f.url))
        else if (what === "look") Quickshell.execDetached(["gdbus", "call", "--session", "--dest", "org.dynos.Vault", "--object-path", "/org/dynos/Vault", "--method", "org.dynos.Vault.Look", JSON.stringify(some.map(f => f.url))])
        else if (what === "folder") { awaited = Ground.unused(files.map(f => f.name), "New Folder"); order("folder", [], folder, [awaited]) }
        else order(what, paths, folder)
    }
    Process {
        id: paste
        command: ["sh", "-c", "wl-paste -n -t x-special/gnome-copied-files 2>/dev/null || { echo copy; wl-paste -n -t text/uri-list 2>/dev/null; }"]
        stdout: StdioCollector {
            onStreamFinished: {
                const [verb, ...rest] = text.split(/\r?\n/), urls = rest.filter(u => u.startsWith("file://"))
                if (urls.length) lying.order(verb === "cut" ? "move" : "copy", urls, lying.folder)
            }
        }
    }

    // ---- which apps open them: gio knows, and says it in a few hundredths of a second ---------------------------------------
    property var able: ({ kinds: [], apps: [] })
    property var waiting: null
    property var homes: []                // the folders of the home folder that are there, for Move To
    function withMenu(some, show, pile) { // `show` comes when it is known, or when it takes too long
        able = { kinds: [], apps: [] }
        homes = []
        waiting = null                    // whoever asked before has another menu now
        if (!some.length || !pile && some.some(f => f.folder || f.disk)) return show()
        waiting = show
        openers.cut = openers.running     // what still runs is ended by this, and its half answer is about the files before
        const places = pile ? 'for d in Documents Downloads Pictures Music Videos; do [ -d "$HOME/$d" ] && echo "@ $HOME/$d"; done; ' : ""
        openers.exec(["sh", "-c", places + 'for f; do gio info -a standard::content-type -- "$f" | sed -n "s/.*content-type: //p"; done | sort -u | while read -r kind; do echo "= $kind"; gio mime "$kind"; done', "openers"].concat(some.slice(0, 20).map(f => f.path)))
        late.restart()
    }
    function known() { late.stop(); const show = waiting; waiting = null; if (show) show() }
    Timer { id: late; interval: 400; onTriggered: lying.known() }
    Process {
        id: openers
        property bool cut: false
        environment: ({ LC_ALL: "C" })
        stdout: StdioCollector { onStreamFinished: { if (openers.cut) { openers.cut = false; return } lying.able = Files.openers(text); lying.homes = text.split("\n").filter(l => l.startsWith("@ ")).map(l => l.slice(2)); lying.known() } }
    }
    function withs(some) {
        const paths = some.map(f => f.path), apps = able.apps.filter(id => { const entry = desk.apps.entryOf(id); return entry && !entry.noDisplay }), first = able.standard
        if (!apps.length) return [{ label: "No app is known for this", off: true }]
        const item = id => ({ label: desk.apps.nameOf(id) + (id === first ? " (default)" : ""), run: () => desk.apps.run(["gtk-launch", id].concat(paths)) })
        const rest = apps.filter(id => id !== first).sort((a, b) => desk.apps.nameOf(a).localeCompare(desk.apps.nameOf(b)))
        return (apps.includes(first) ? [item(first)].concat(rest.length ? [{ line: true }] : []) : []).concat(rest.map(item), [{ line: true },
            { label: "Always Open With", items: apps.map(id => ({ label: desk.apps.nameOf(id), checked: id === first || undefined, run: () => { for (const kind of able.kinds) Quickshell.execDetached(["gio", "mime", kind, id + ".desktop"]); desk.apps.run(["gtk-launch", id].concat(paths)) } })) }])
    }

    function menuOf(some) {
        const by = (id, label) => ({ label: label, checked: prefs.desktopSort === id, run: () => prefs.desktopSort = id })
        const old = some.length ? [] : Piles.oldOf(mine, Piles.dayOf(Date.now()))
        if (!some.length) return [
            { label: "New Folder", key: "⇧⌘N", run: () => act("folder", []) },
            { label: "Paste", key: "⌘V", run: () => act("paste", []) },
            { label: "Undo", key: "⌘Z", run: () => act("undo", []) }, { line: true },
            { label: "Use Stacks", checked: prefs.desktopStacks, run: () => prefs.desktopStacks = !prefs.desktopStacks },
            { label: "Group Stacks By", items: Piles.WAYS.map(w => ({ label: w[1], checked: prefs.desktopStacksBy === w[0], run: () => { prefs.desktopStacksBy = w[0]; prefs.desktopStacks = true } })) },
            stacks ? { label: "Clean Up", off: !pins().length, run: () => pin(pins().reduce((all, n) => Object.assign(all, { [n]: null }), {})) }
                   : { label: "Clean Up", off: prefs.desktopSort !== "", run: () => place(Ground.arrange(files.map(f => f.name), {}, lying.grid, false)) }].concat(stacks ? [] : [
            { label: "Sort By", items: [by("", "None"), { line: true }, by("name", "Name"), by("kind", "Kind"), by("added", "Date Added")] }], old.length ? [
            { label: "Put Away " + (old.length > 1 ? old.length + " Files" : "1 File") + " Older Than " + Piles.OLD + " Days", run: () => putAway(old) }] : [], [{ line: true },
            { label: "Show Internal Disks", checked: prefs.desktopDisks, run: () => prefs.desktopDisks = !prefs.desktopDisks }, { line: true },
            { label: "Open Desktop in Vault", run: () => desk.apps.run(["dynos-vault", folder]) },
            { label: "Open Desktop in Quantum", run: () => desk.apps.run(["dynos-quantum"], folder) }, { line: true },
            { label: "Change Wallpaper…", run: () => desk.dynoshell("island", "settingsPage", "wallpaper") }])
        const one = some.length === 1, urls = some.map(f => f.url), out = some.filter(f => f.disk)
        if (out.length) return [{ label: "Open", key: "⌘O", run: () => open(some) }, { line: true },
            { label: out.length > 1 ? "Eject " + out.length + " Disks" : "Eject “" + Ground.shownAs(out[0].name) + "”", key: "⌘E", run: () => act("eject", some) }, { line: true },
            { label: "Get Info", key: "⌘I", run: () => act("info", some) }]
        return [{ label: "Open", key: "⌘O", run: () => open(some) }].concat(some.some(f => f.folder) ? [] : [{ label: "Open With", items: withs(some) }], [
            { label: "Show in Vault", run: () => vault("ShowItems", urls) }, { line: true },
            { label: "Get Info", key: "⌘I", run: () => act("info", some) }, { label: "Quick Look", key: "Space", run: () => act("look", some) }], one ? [{ label: "Rename", key: "↩", run: () => naming(some[0].name) }] : [], [
            { label: "Duplicate", key: "⌘D", run: () => act("duplicate", some) },
            { label: one ? "Compress" : "Compress " + some.length + " Items", run: () => order("compress", some.map(f => f.path), folder, [one ? some[0].name : "Archive"]) }, { line: true },
            { label: one ? "Copy" : "Copy " + some.length + " Items", key: "⌘C", run: () => act("copy", some) },
            { label: "Share with AirDrop…", run: () => desk.act.airdrop(some.map(f => f.path)) }, { line: true },
            { label: "Move to Trash", key: "⌘⌫", run: () => act("trash", some) }])
    }
    // Of a whole pile. Each of these is one job of Vault, so one Undo takes all of it back.
    function menuOfPile(some, pile) {
        const urls = some.map(f => f.url), paths = some.map(f => f.path), many = some.length + " Items", given = able.apps.length ? withs(some) : []
        const into = path => ({ label: path.slice(path.lastIndexOf("/") + 1), run: () => order("move", paths, path) })
        const near = mine.filter(f => f.folder && !f.path.endsWith(".app") && !paths.includes(f.path)).slice(0, 12).map(f => into(f.path)), far = homes.map(into)
        return [{ label: "Open All", run: () => openAll(some) }].concat(given.length ? [{ label: "Open With", items: given }] : [], [
            { label: "Show in Vault", run: () => vault("ShowItems", urls) }, { line: true },
            { label: "New Folder with These", run: () => { awaited = unusedName(pile.name); order("folder", paths, folder, [awaited]) } },
            { label: "Compress", run: () => order("compress", paths, folder, [pile.name.replace(/\//g, "-")]) }],
            near.length + far.length ? [{ label: "Move To", items: near.concat(near.length && far.length ? [{ line: true }] : [], far) }] : [], [{ line: true },
            { label: "Copy " + many, key: "⌘C", run: () => act("copy", some) },
            { label: "Share with AirDrop…", run: () => desk.act.airdrop(paths) }, { line: true },
            { label: "Keep in This Place", checked: pile.fixed, run: () => pin({ [pile.key]: pile.fixed ? null : pile.place }) }, { line: true },
            { label: "Move to Trash", key: "⌘⌫", run: () => act("trash", some) }])
    }
    function unusedName(name) { return Ground.unused(files.map(f => f.name), name.replace(/\//g, "-")) }
    function openAll(some) {
        if (some.length <= 10) return open(some, true)
        desk.act.sure({ title: "Open " + some.length + " files?", text: "Each of them opens in its app.", word: "Open All", run: () => open(some, true) })
    }
    function pins() { return Object.keys(places).filter(n => n.startsWith("//" + stacks + " ")) }
    function putAway(old) {               // into a folder that says until when; Undo brings them back
        const until = new Date(Piles.dayOf(Date.now(), Piles.OLD))
        order("folder", old.map(f => f.path), folder, [unusedName("Files until " + until.getDate() + " " + Piles.MONTHS[until.getMonth()] + " " + until.getFullYear())])
    }
    property var grid: null               // of the view, for Clean Up and Keep in This Place
}
