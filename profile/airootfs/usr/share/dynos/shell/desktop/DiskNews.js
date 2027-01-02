.pragma library

// What is said about a disk that is plugged in or ejected. An idea of Tepi (MIT, R. Revaldo Vabiansyah).

// Those that are new, and none of them at the start: what was there before nobody has just plugged in. `known`: their ids, or null.
function fresh(known, all) { return known === null ? [] : all.filter(d => d.disk !== "disk" && !known.includes(d.id)) }

// As the maker of the disk counts: thousands, not 1024.
function size(bytes) {
    const units = ["bytes", "KB", "MB", "GB", "TB"]
    let n = Math.max(0, bytes), i = 0
    while (n >= 999.5 && i < units.length - 1) { n /= 1000; ++i }
    return (i < 2 || n >= 100 ? Math.round(n) : Number(n.toFixed(n >= 10 ? 1 : 2))) + " " + units[i]
}

// The answer of `df --output=avail,size -B1`. Nothing when it says something else: then only the name is shown.
function room(text) {
    const hit = /^\s*(\d+)\s+(\d+)\s*$/m.exec(String(text))
    return hit && Number(hit[2]) > 0 ? size(Number(hit[1])) + " free of " + size(Number(hit[2])) : ""
}

const SHOWN = 8                           // s: longer than other banners, so that a hand gets to its buttons. It is gone after that, and with it the helper that waits for them
const LOST = 60                           // s: a helper that nobody told of the end
function toast(title, text) { return ["timeout", String(LOST), "notify-send", "-a", "Vault", "-i", "drive-removable-media", "-t", String(SHOWN * 1000), "-h", "boolean:transient:true", title, text] }
function greeting(name, text) { return toast("“" + name + "” is connected", text).concat(["-A", "open=Open", "-A", "eject=Eject"]) }
