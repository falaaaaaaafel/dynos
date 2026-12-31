.pragma library
.import "Ground.js" as Ground

// Stacks: the files on the desktop in piles, by what they are or how old they are. Which file belongs to which pile, where the
// piles and the files of an open one lie, how the cards of a pile lie on each other, and how it is turned through.

// ---- which pile ---------------------------------------------------------------------------------------
const KINDS = [["screenshot", "Screenshots"], ["image", "Images"], ["pdf", "PDF Documents"], ["document", "Documents"], ["table", "Spreadsheets"], ["slides", "Presentations"], ["video", "Movies"],
    ["sound", "Music"], ["archive", "Archives"], ["code", "Code"], ["folder", "Folders"], ["other", "Other"]]
const SIZES = [[1e9, "Over 1 GB"], [1e8, "100 MB to 1 GB"], [1e7, "10 MB to 100 MB"], [1e6, "1 MB to 10 MB"], [0, "Under 1 MB"]]
const MONTHS = ["January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"]
const TAGS = ["Red", "Orange", "Yellow", "Green", "Blue", "Purple", "Gray"] // in the order of Vault (core/Tags.cpp)
const WAYS = [["kind", "Kind"], ["added", "Date Added"], ["modified", "Date Modified"], ["size", "Size"], ["tag", "Tag"]]
const OLD = 30                            // days

function dayOf(time, back) { const d = new Date(time); return new Date(d.getFullYear(), d.getMonth(), d.getDate() - (back || 0)).getTime() } // when a day began; summer time makes some of them longer
function since(file, by) { return by === "modified" ? file.time : file.added || file.time }

// { id, name, rank } of the pile of one file. `today`: when this day began.
function pileOf(file, by, today) {
    if (by === "added" || by === "modified") {
        const time = since(file, by), d = new Date(time), year = d.getFullYear(), month = d.getMonth()
        for (const [back, name] of [[0, "Today"], [1, "Yesterday"], [7, "Previous 7 Days"], [30, "Previous 30 Days"]]) if (time >= dayOf(today, back)) return { id: "day" + back, name: name, rank: back }
        return year === new Date(today).getFullYear() ? { id: year + "-" + (month + 1), name: MONTHS[month], rank: 100 - month } : { id: String(year), name: String(year), rank: 10000 - year }
    }
    if (by === "size") {
        if (file.folder) return { id: "folder", name: "Folders", rank: SIZES.length }
        const i = SIZES.findIndex(s => (file.size || 0) >= s[0])
        return { id: String(i), name: SIZES[i][1], rank: i }
    }
    if (by === "tag") {
        const tag = (file.tags || [])[0]
        if (!tag) return { id: "", name: "No Tags", rank: 2 }
        const i = TAGS.findIndex(t => t.toLowerCase() === tag.toLowerCase())
        return i < 0 ? { id: tag, name: tag, rank: 1 } : { id: TAGS[i], name: TAGS[i], rank: i / TAGS.length }
    }
    const group = file.group === "text" ? "document" : file.group === "image" && /^screen[ _-]?shot/i.test(file.name) ? "screenshot" : file.group, i = KINDS.findIndex(k => k[0] === group), kind = KINDS[i] || KINDS[KINDS.length - 1]
    return { id: kind[0], name: kind[1], rank: KINDS.indexOf(kind) }
}
// [{ key, name, files: names, the newest first }]. No file and no disk can be called "//…".
function sectionsOf(files, by, today) {
    const all = {}
    for (const f of files) {
        const p = pileOf(f, by, today), key = "//" + by + " " + p.id
        if (!all[key]) all[key] = { key: key, name: p.name, rank: p.rank, files: [] }
        all[key].files.push(f)
    }
    const newest = (a, b) => since(b, by) - since(a, by) || a.name.localeCompare(b.name)
    return Object.values(all).sort((a, b) => a.rank - b.rank || a.name.localeCompare(b.name)).map(s => ({ key: s.key, name: s.name, files: s.files.sort(newest).map(f => f.name) }))
}
function isPile(name) { return name.startsWith("//") }
function moreOf(key) { return key + "//more" }     // the cell that stands for the files an open pile has no room for
function isMore(name) { return isPile(name) && name.endsWith("//more") }

// When each file came here. The disk does not say it, so the desktop writes down when it sees a new one. `live`: it was watching;
// what was there before the first look is as old as the file says. `before`: the files of the last look, `left`: those that went
// lately. One that comes back at once was only saved, and one that comes as another one goes was given a new name.
function datesOf(files, before, dates, left, live, now) {
    const here = {}, next = {}, away = {}
    for (const f of files) here[f.name] = f
    for (const n in left) if (now - left[n].at < 10000 && !here[n]) away[n] = left[n]
    for (const f of before) if (!here[f.name] && dates[f.name]) away[f.name] = { at: now, added: dates[f.name], time: f.time, size: f.size }
    for (const f of files) {
        const back = left[f.name] && now - left[f.name].at < 10000 ? f.name : "", twin = back || dates[f.name] ? "" : Object.keys(away).find(n => away[n].at === now && away[n].time === f.time && away[n].size === f.size)
        next[f.name] = dates[f.name] || (back ? left[back].added : twin ? away[twin].added : live ? now : f.time)
        if (twin) delete away[twin]
    }
    return { dates: next, left: away }
}
// What getfattr says of many files at once: { path: tags }. It writes what could be misread as \\ and three digits.
function tagsOf(text) {
    const all = {}, plain = t => t.replace(/\\(?:([0-7]{3})|(.))/g, (m, code, sign) => code ? String.fromCharCode(parseInt(code, 8)) : sign)
    let path = ""
    for (const line of text.split("\n")) {
        const file = /^# file: (.*)$/.exec(line), tags = /^user\.xdg\.tags="(.*)"$/.exec(line)
        if (file) path = plain(file[1]); else if (tags && path) all[path] = plain(tags[1]).split(",").map(t => t.trim()).filter(t => t)
    }
    return all
}
// What nobody has touched for so long: not written, not put here. Folders stay.
function oldOf(files, today) { return files.filter(f => !f.folder && !f.disk && Math.max(f.time, f.added || 0) < dayOf(today, OLD)) }

// ---- where they lie ------------------------------------------------------------------------------------
// Room for some that all want more: the small ones get what they want, the others the same each.
function share(wanted, room) {
    const out = wanted.map(() => 0), order = wanted.map((w, i) => i).sort((a, b) => wanted[a] - wanted[b])
    let left = Math.max(0, room)
    order.forEach((i, n) => { out[i] = Math.min(wanted[i], Math.floor(left / (order.length - n))); left -= out[i] })
    return out
}
// The disks and piles go down column by column, as sorted files do. The files of an open pile get columns of their own beside it,
// and what lies behind slides to the left by just as many: nobody changes the row, so nobody crosses the way of another one. What
// has a place of its own (`kept`: { key: { c, r } }) keeps it. More files than there is room for: a last cell stands for the rest.
// → { places: { name: { c, r } }, names: in order, heads: { name: key } of the disks and piles, open: { key: true },
//     inside: { file: the key of the pile it lies in }, rest: { moreOf(key): files } }
function lay(grid, disks, sections, wanted, kept) {
    const rows = grid.rows, cells = grid.columns * rows, places = {}, taken = {}, names = [], inside = {}, rest = {}, shown = {}, open = {}
    const heads = disks.map(d => ({ key: d, name: d, files: [] })).concat(sections.map(s => s.files.length > 1 ? { key: s.key, name: s.key, files: s.files } : { key: s.key, name: s.files[0], files: [] }))
    const put = (name, p) => { places[name] = p; taken[Ground.key(p)] = true }, isFree = (c, r) => !taken[c + " " + r]
    for (const h of heads) { const p = kept[h.key]; if (p && p.c < grid.columns && p.r < rows && isFree(p.c, p.r)) { h.fixed = true; h.c = p.c; h.r = p.r; put(h.name, { c: p.c, r: p.r }) } }
    // As if all were closed.
    const loose = heads.filter(h => !h.fixed)
    let at = 0
    for (const h of loose) { while (at < cells && !isFree(Math.floor(at / rows), at % rows)) ++at; const i = Math.min(at++, cells - 1); h.c = Math.floor(i / rows); h.r = i % rows }
    // Then one open pile after the other, from the right.
    const opened = heads.filter(h => h.files.length && wanted.includes(h.key)).sort((a, b) => a.c - b.c || a.r - b.r)
    let spare = grid.columns - loose.reduce((most, h) => Math.max(most, h.c + 1), 0)
    const part = share(opened.map(h => Math.ceil(h.files.length / rows)), spare)
    spare -= part.reduce((a, b) => a + b, 0)
    opened.forEach((h, i) => {
        const room = [], most = part[i] + spare
        let columns = 0, left = 0
        for (let c = h.c + 1; c < grid.columns && columns < most && room.length < h.files.length; ++c, ++columns, ++left) for (let r = 0; r < rows; ++r) if (isFree(c, r)) room.push({ c: c, r: r })
        for (let c = h.c - 1; c >= 0 && columns < most && room.length < h.files.length; --c, ++columns) for (let r = 0; r < rows; ++r) if (isFree(c, r) && !loose.some(o => o.c === c && o.r === r)) room.push({ c: c, r: r }) // it was put at the left edge
        spare -= columns - part[i]
        if (!room.length) return
        const all = h.files.length <= room.length
        h.out = all ? h.files : h.files.slice(0, room.length - 1).concat([moreOf(h.key)])
        if (!all) rest[moreOf(h.key)] = h.files.slice(room.length - 1)
        open[h.key] = true
        for (const o of loose) if (o.c > h.c && o !== h) o.c += left
        h.out.forEach((name, k) => put(name, room[k]))
    })
    at = 0
    for (const h of loose) {
        for (at = Math.max(at, h.c * rows + h.r); at < cells && !isFree(Math.floor(at / rows), at % rows);) ++at
        put(h.name, at < cells ? { c: Math.floor(at / rows), r: at % rows } : Ground.free(grid, taken, h)); ++at
    }
    for (const h of heads) {
        names.push(h.name)
        shown[h.name] = h.key
        for (const name of h.out || []) names.push(name)
        for (const name of h.files) if (!places[name]) inside[name] = h.key
    }
    return { places: places, names: names, heads: shown, open: open, inside: inside, rest: rest }
}
// Piles (or disks) that were carried by (dx, dy) and let go beside everything: where they stay from now on. `heads`: { name: key }.
function pin(names, heads, places, kept, grid, dx, dy) {
    const taken = {}, out = {}
    for (const name in heads) if (!names.includes(name) && kept[heads[name]]) taken[Ground.key(places[name])] = true
    for (const name of names) {
        if (!heads[name] || !places[name]) continue
        const from = Ground.at(grid, places[name]), to = Ground.cellAt(grid, from.x + dx, from.y + dy), p = taken[Ground.key(to)] ? Ground.free(grid, taken, to) : to
        taken[Ground.key(p)] = true
        if (Ground.key(p) !== Ground.key(places[name])) out[heads[name]] = p
    }
    return out
}

// ---- the cards of a pile --------------------------------------------------------------------------------
// `deep`: how many lie on it. The first three are seen, turned like those that hang from the pointer (look/FileIcons.js, pile);
// one that is turned away (below 0) goes to the side and is gone after its half. Everything between is on the way, so there is
// no jump whatever the fingers do.
const TURNS = [0, -7, 9]
const SEEN = TURNS.length
const LOOSE = { x: 0, turn: 0, seen: 1, words: 1 } // one that lies by itself
function pose(deep) {
    if (deep < 0) { const off = Math.min(1, -deep); return { x: -off * Ground.ICON / 2, turn: 0, seen: 1 - off, words: 0 } }
    const i = Math.min(SEEN - 1, Math.floor(deep)), next = Math.min(SEEN - 1, i + 1)
    return { x: 0, turn: TURNS[i] + (TURNS[next] - TURNS[i]) * (deep - i), seen: Math.max(0, Math.min(1, SEEN - deep)), words: 0 }
}
function between(a, b, t) { return { x: a.x + (b.x - a.x) * t, turn: a.turn + (b.turn - a.turn) * t, seen: a.seen + (b.seen - a.seen) * t, words: a.words + (b.words - a.words) * t } }

// A pile is a `line` of files and a place `at` in it, which moves: at 2.5 the third is half turned away. Fingers turn one file for
// each half of its width, a wheel one for each notch.
const EACH = Ground.ICON / 2
function turned(line, at, by) { return Math.max(0, Math.min(line.length - 1, at + by)) }
// The files of a pile have changed: where the pile has to be so that the card which lies on top stays there. New ones in front of
// it then come to lie on it, one after the other.
function follow(line, at, next) {
    for (let i = Math.max(0, Math.floor(at)); i < line.length; ++i) { const j = next.indexOf(line[i]); if (j >= 0) return at + j - i }
    return 0
}
// Back to the newest from far away: only the cards that are seen are turned, not all those between.
function shorten(line, at) {
    const i = Math.floor(at)
    return i <= SEEN ? { line: line, at: at } : { line: line.slice(0, SEEN).concat(line.slice(i)), at: at - i + SEEN }
}
// The cards that there have to be, `ahead` more than are seen.
function cards(line, at, ahead) { return line.slice(Math.max(0, Math.floor(at)), Math.max(0, Math.ceil(at + SEEN) + ahead)) }
