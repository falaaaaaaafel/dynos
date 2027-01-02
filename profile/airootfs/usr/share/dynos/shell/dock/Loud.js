.pragma library

// Which of the sounds that play belong to an app of the Dock, and how loud it is after a turn of the wheel. An idea of Tepi (MIT, R. Revaldo
// Vabiansyah). What is read is the text of `pactl --format=json list sink-inputs`, and it may be anything.

const STEP = 5                            // percent for a notch
const plain = text => String(text || "").toLowerCase().replace(/\.(desktop|exe|bin)$/, "").replace(/^.*[\/.]/, "").replace(/[^a-z0-9]/g, "")

// `app`: { pids: [of its windows], names: [its id, the class of its windows, its name, its command] }. A browser plays from a process of its
// own, so a name is as good as the number of the process.
function of(text, app) {
    let all = null
    try { all = JSON.parse(text) } catch (e) {}
    if (!Array.isArray(all)) return []
    const names = app.names.map(plain).filter(n => n.length > 1), out = []
    for (const one of all) {
        const is = one && one.properties || {}, index = Number(one && one.index)
        if (!Number.isInteger(index) || index < 0) continue
        const mine = app.pids.includes(Number(is["application.process.id"])) || ["application.id", "pipewire.access.portal.app_id", "application.process.binary", "application.name"].some(k => names.includes(plain(is[k])))
        if (!mine) continue
        const loud = Object.values(one.volume || {}).map(v => parseInt(v && v.value_percent, 10)).filter(v => v >= 0)
        out.push({ index: index, percent: loud.length ? Math.max(...loud) : 100, muted: one.mute === true })
    }
    return out
}

// One that is louder than all of it already (another program allows that) only gets quieter.
function after(percent, steps) { return Math.max(0, Math.min(Math.max(100, percent), Math.round(percent / STEP) * STEP + steps * STEP)) }
