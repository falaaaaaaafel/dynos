.pragma library

// Every menu of Photon, as items for MenuSheet and for the menu bar of the desktop. `id` is what Theatre.run() does, `key`
// how it is reached from the keyboard, `also` another key, or several, for the same. `s` is what the window shows now: Theatre.state.
const LINE = { line: true }
const SPEEDS = [0.25, 0.5, 0.75, 1, 1.25, 1.5, 2, 3, 4]
const ASPECTS = [["", "As in the Film"], ["16:9", "16:9"], ["4:3", "4:3"], ["2.39:1", "2.39:1"], ["1:1", "1:1"], ["9:16", "9:16"]]
const MIXES = [["", "As in the Film"], ["mono", "Mono"], ["left", "Left on Both Sides"], ["right", "Right on Both Sides"], ["swap", "Left and Right Swapped"], ["voices", "Voices Louder"]]
const LOOPS = [["", "Off"], ["one", "This One"], ["all", "All"]]

function join() {                         // parts with a line between them; no line without something on both sides
    let all = []
    for (const part of arguments) { const some = part.filter(i => i); if (some.length) all = all.concat(all.length ? [LINE] : [], some) }
    return all
}
function item(id, label, key, off, also) { return { id: id, label: label, key: key || "", off: off || undefined, also: also } }
function tick(id, label, key, on, off, also) { return { id: id, label: label, key: key || "", checked: on === true, off: off || undefined, also: also } }
function choice(id, list, chosen) { return list.map(i => ({ id: id + ":" + i[0], label: i[1], checked: chosen === i[0] })) }
function sub(label, items, off) { return { label: label, items: items, off: off || items.length === 0 || undefined } }

function ratio(speed) { return Math.round(speed * 100) / 100 + "×" }
function speeds(s) { return SPEEDS.map(v => ({ id: "speed:" + v, label: v === 1 ? "Normal" : ratio(v), checked: Math.abs(s.speed - v) < 1e-6 })) }
function tracks(id, list, none) {
    const own = list.map(t => ({ id: id + ":" + t.id, label: t.name + (t.detail ? "  " + t.detail : ""), checked: t.on }))
    return none ? [{ id: id + ":0", label: none, checked: !list.some(t => t.on) }].concat(own.length ? [LINE] : [], own) : own
}
function voices(s) { return tracks("voice", s.voices, "None") }
function words(s) { return tracks("word", s.words, "Off").concat([LINE, item("add-words", "Add Subtitles…"), item("panel:words", "Subtitle Settings", "⌥⌘3")]) }
function seconds(s) { return [{ id: "word2:0", label: "Off", checked: s.word2 === 0 }].concat(s.words.length ? [LINE] : [], s.words.map(t => ({ id: "word2:" + t.id, label: t.name, checked: s.word2 === t.id }))) }
function presets(s) { return s.presets.map(p => ({ id: "preset:" + p.id, label: p.name, checked: s.preset === p.id })).concat(s.preset === "own" ? [{ id: "preset:own", label: "Own", checked: true }] : []) }
function recent(s) { return s.recent.slice(0, 12).map(r => ({ id: "recent:" + r.path, label: r.title })).concat(s.recent.length ? [LINE, item("clear-recent", "Clear Menu")] : []) }
function chapters(s) { return s.chapters.map((c, i) => ({ id: "chapter:" + i, label: c.title, key: s.clock(c.time), checked: s.chapter === i })) }

function all(s) {
    const no = !s.open, still = !s.film, cut = no || !s.can
    return [
        { title: "File", items: join(
            [item("new-window", "New Window", "⌘N"), item("record:film", "New Movie Recording", "⇧⌘N"), item("record:sound", "New Audio Recording", "⌃⌥⌘N"), item("record:screen", "New Screen Recording", "⌃⌘N")],
            [item("open", "Open File…", "⌘O"), item("folder", "Open Folder…", "⇧⌘O"), item("address", "Open Location…", "⌘U", false, "⌘L"), sub("Open Recent", recent(s)), item("add", "Add to Playlist…", "⌥⌘O", no)],
            [item("save", "Save", "⌘S", !s.unsaved), item("save-as", "Save As…", "⇧⌘S", cut), item("revert", "Revert to Original", "", !s.edited), item("export", "Export…", "⇧⌘E", no || s.remote)],
            [item("save-picture", "Save This Picture", "⌥⌘S", still), item("copy-file", "Copy File", "⌃⌘C", no || s.remote), item("show", "Show in Vault", "", no || s.remote)],
            [item("close", "Close", "⌘W")]) },
        { title: "Edit", items: join(
            [item("undo", s.undo ? "Undo " + s.undo : "Undo", "⌘Z", !s.undo), item("redo", s.redo ? "Redo " + s.redo : "Redo", "⇧⌘Z", !s.redo)],
            [item("copy-picture", "Copy Picture", "⌘C", still)],
            [item("rotate:-90", "Rotate Left", "⇧⌘L", cut || still), item("rotate:90", "Rotate Right", "⇧⌘R", cut || still), item("flip:x", "Flip Horizontal", "⇧⌘H", cut || still), item("flip:y", "Flip Vertical", "⇧⌘V", cut || still), item("crop", "Crop…", "⌘K", cut || still)],
            [item("edit", s.editing ? "Hide Clips" : "Show Clips", "⌘E", cut), item("trim", "Trim…", "⌘T", cut), item("split", "Split Clip", "⌘Y", cut), item("delete", "Delete", "⌫", !s.editing || !s.chosen), item("append", "Add Clip to End…", "", cut)],
            [item("title", "Add Title", "⇧⌘T", cut || still), item("hide", "Blur a Part", "⇧⌘B", cut || still)],
            [tick("silence", "Remove Sound", "", s.silent, cut), item("replace-sound", s.sound ? "Use Its Own Sound" : "Replace Sound…", "", cut), item("mute-range", "Mute from Start to End Mark", "", cut || !s.range)],
            [item("settings", "Settings…", "⌘,")]) },
        { title: "View", items: join(
            [item("full", s.full ? "Exit Full Screen" : "Enter Full Screen", "⌃⌘F", false, ["⌘F", "F"]), tick("float", "Float on Top", "⌥⌘P", s.floats)],
            [item("size:half", "Half Size", "⌘0", still || s.full), item("size:actual", "Actual Size", "⌘1", still || s.full), item("size:double", "Double Size", "⌘2", still || s.full), item("size:fit", "Fit to Screen", "⌘3", still || s.full), item("size:bigger", "Increase Size", "⌘+", still || s.full, "⌘="), item("size:smaller", "Decrease Size", "⌘−", still || s.full, "⌘-")],
            [tick("fill", "Fill the Window", "", s.fill, still), tick("bars", "Cut Off Black Bars", "", s.bars, still || s.remote), sub("Shape", choice("aspect", ASPECTS, s.aspect), still)],
            [tick("playlist", "Playlist", "⌥⌘L", s.playlist), tick("panel:info", "Info", "⌘I", s.panel === "info", no), tick("panel:picture", "Picture", "⌥⌘1", s.panel === "picture", still), tick("panel:sound", "Sound", "⌥⌘2", s.panel === "sound", no), tick("panel:words", "Subtitles", "⌥⌘3", s.panel === "words", still)],
            [tick("curve", "Loudness Curve", "", s.curve)]) },
        { title: "Playback", items: join(
            [item("toggle", s.playing ? "Pause" : "Play", "Space", no), item("shuttle:-1", "Play Backwards", "J", no), item("shuttle:0", "Stop", "K", no), item("shuttle:1", "Faster", "L", no), sub("Speed", speeds(s), no)],
            [item("jump:-5", "Back 5 Seconds", "←", no), item("jump:5", "Forward 5 Seconds", "→", no), item("frame:-1", "Back One Picture", ",", still), item("frame:1", "Forward One Picture", ".", still), item("start", "Go to Start", "⌘←", no), item("end", "Go to End", "⌘→", no), item("time", "Go to Time…", "⌘G", no)],
            [item("mark:a", "Repeat from Here", "I", no), item("mark:b", "Repeat to Here", "O", no), item("mark:", "Clear Marks", "⇧I", !s.marked)],
            [sub("Chapters", chapters(s)), item("next-chapter", "Next Chapter", "⌥→", !s.chapters.length), item("last-chapter", "Previous Chapter", "⌥←", !s.chapters.length)],
            [item("next", "Next", "N", !s.hasNext), item("last", "Previous", "P", no), sub("Repeat", choice("loop", LOOPS, s.loop)), tick("shuffle", "Shuffle", "", s.shuffle, s.count < 2)]) },
        { title: "Sound", items: join(
            [item("louder", "Louder", "↑"), item("softer", "Softer", "↓"), tick("mute", "Mute", "M", s.muted)],
            [sub("Audio Track", voices(s), no || !s.voices.length), sub("Equaliser", presets(s)), sub("Channels", choice("mix", MIXES, s.mix))],
            [tick("night", "Night Mode", "", s.night), tick("even", "Same Loudness for All", "", s.even)]) },
        { title: "Subtitles", items: join(
            [tick("words", "Show Subtitles", "C", s.wordsOn, !s.words.length)],
            [sub("Track", tracks("word", s.words, "Off"), still), sub("Second Track", seconds(s), !s.words.length), item("add-words", "Add Subtitles…", "", still)],
            [item("words-size:1", "Larger", "", !s.words.length), item("words-size:-1", "Smaller", "", !s.words.length), item("words-delay:-1", "Earlier", "[", !s.words.length), item("words-delay:1", "Later", "]", !s.words.length)]) },
        { title: "Window", items: join([item("minimize", "Minimize", "⌘M"), item("zoom", "Zoom")], [item("exports", "Exports", "⌥⌘E", !s.exports)]) },
        { title: "Help", items: [item("keys", "Keyboard Shortcuts")] }
    ]
}

// On the film, and behind the button with the dots: what one wants most.
function short(s) {
    const menus = all(s), of = id => { for (const m of menus) for (const i of m.items) if (i.id === id) return i.off ? null : i; return null }
    if (!s.open) return join([of("open"), of("folder"), of("address")], [of("record:film"), of("record:sound"), of("record:screen")], [of("settings"), of("keys")])
    return join(
        [of("edit"), of("export"), of("save-picture"), of("copy-picture"), of("copy-file"), of("show")],
        [sub("Speed", speeds(s)), s.voices.length > 1 ? sub("Audio Track", voices(s)) : null, s.film ? sub("Subtitles", words(s)) : null, s.chapters.length ? sub("Chapters", chapters(s)) : null, sub("Repeat", choice("loop", LOOPS, s.loop))],
        [of("playlist"), of("panel:info"), of("panel:picture"), of("panel:sound"), of("float"), of("full")])
}

// ---- keys ----------------------------------------------------------------------------------------------------------------------
// Command arrives as Meta, or as the key that dynOS translates it to for apps: both are ⌘. dynOS sends ⌘← as Home and ⌥← as a
// jump over a word, so these two are named after what the user pressed.
const NAMES = {}
NAMES[Qt.Key_Backspace] = NAMES[Qt.Key_Delete] = "⌫"; NAMES[Qt.Key_Up] = "↑"; NAMES[Qt.Key_Down] = "↓"; NAMES[Qt.Key_Left] = "←"; NAMES[Qt.Key_Right] = "→"; NAMES[Qt.Key_Space] = "Space"
const PLAIN = { "{": "[", "}": "]", "<": ",", ">": ".", "|": "\\", "_": "-" }
const KEYS = {}
KEYS[Qt.Key_Home] = "⌘←"; KEYS[Qt.Key_End] = "⌘→"
KEYS[Qt.Key_MediaTogglePlayPause] = KEYS[Qt.Key_MediaPlay] = KEYS[Qt.Key_MediaPause] = "Space"; KEYS[Qt.Key_MediaNext] = "N"; KEYS[Qt.Key_MediaPrevious] = "P"; KEYS[Qt.Key_MediaStop] = "K"
function pressed(e) {
    if (KEYS[e.key]) return KEYS[e.key]
    const sign = NAMES[e.key] || (e.key > 32 && e.key < 127 ? String.fromCharCode(e.key) : "")
    if (!sign) return ""
    const command = (e.modifiers & (Qt.ControlModifier | Qt.MetaModifier)) !== 0, option = (e.modifiers & Qt.AltModifier) !== 0, shift = (e.modifiers & Qt.ShiftModifier) !== 0
    if ((sign === "←" || sign === "→") && (command || option)) return "⌥" + sign
    const both = (e.modifiers & Qt.ControlModifier) !== 0 && (e.modifiers & Qt.MetaModifier) !== 0
    return (both ? "⌃" : "") + (option ? "⌥" : "") + (shift && sign !== "+" ? "⇧" : "") + (command ? "⌘" : "") + (PLAIN[sign] || sign)
}
function find(menus, key) { for (const m of menus) for (const i of m.items) if (key && (i.key === key || [].concat(i.also || []).indexOf(key) >= 0)) return i; return null }
