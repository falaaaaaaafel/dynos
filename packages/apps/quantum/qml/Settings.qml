import QtQuick

// What the user has set. A profile is a name with some of these set otherwise, and perhaps a command and a folder.
QtObject {
    id: settings
    readonly property var plain: ({ family: "", size: 13, spacing: 1.15, theme: "Newton", clear: 0, shape: 1, blink: true, strip: false, warmth: false, guard: true, restore: false, greets: true })
    property var own: read("settings")    // not in onCompleted: the program asks for them in its own
    property var profiles: read("profiles")
    readonly property var all: Object.assign({}, plain, own)

    function set(name, value) {
        const next = Object.assign({}, own)
        next[name] = value
        own = next
        desk.remember("settings", JSON.stringify(own))
    }
    function forProfile(name) { return profiles[name] ? Object.assign({}, all, profiles[name]) : all }
    function saveProfile(name, what) {
        const next = Object.assign({}, profiles)
        if (what) next[name] = what; else delete next[name]
        profiles = next
        desk.remember("profiles", JSON.stringify(profiles))
    }
    function read(name) {
        try { return JSON.parse(desk.remembered(name, "{}")) || {} } catch (e) { return {} }
    }
}
