.pragma library

// Who wants what: the question of an administrator's permission in plain words. The system tells the name of the action and a
// sentence written for people who know its parts ("Authentication is required to set up a loop device"); a program's own
// sentence is used where there is no better one. Tested in tests/desktop/permission_test.py.

// [action, app (the name of its .desktop file, "" is dynOS itself), what it wants to do]. The first that fits.
var KNOWN = [
    [/^id\.dynos\.update/, "dynos-settings", "update this Mac or go back to an earlier copy"],
    [/^org\.freedesktop\.Flatpak\..*uninstall/, "io.github.kolunmi.Bazaar", "remove an app"],
    [/^org\.freedesktop\.Flatpak\..*(install|update)/, "io.github.kolunmi.Bazaar", "install software"],
    [/^org\.freedesktop\.Flatpak\./, "io.github.kolunmi.Bazaar", "change where apps come from"],
    [/^org\.freedesktop\.udisks2\.(filesystem-mount|filesystem-fstab|loop-setup)/, "org.gnome.DiskUtility", "open a disk"],
    [/^org\.freedesktop\.udisks2\.encrypted-unlock/, "org.gnome.DiskUtility", "unlock an encrypted disk"],
    [/^org\.freedesktop\.udisks2\.(filesystem-unmount|encrypted-lock|loop-delete|eject|power-off)/, "org.gnome.DiskUtility", "eject a disk that is in use"],
    [/^org\.freedesktop\.udisks2\..*(erase|format|sanitize)/, "org.gnome.DiskUtility", "erase a disk"],
    [/^org\.freedesktop\.udisks2\./, "org.gnome.DiskUtility", "make changes to a disk"],
    [/^org\.freedesktop\.(NetworkManager\.settings\.modify\.hostname|hostname1\.)/, "dynos-settings", "change the name of this Mac"],
    [/^org\.freedesktop\.(NetworkManager|ModemManager1|network1|resolve1)\./, "dynos-settings", "change the network settings"],
    [/^org\.freedesktop\.(timedate1|timesync1)\./, "dynos-settings", "change the date and time"],
    [/^org\.freedesktop\.locale1\./, "dynos-settings", "change the language of this Mac"],
    [/^org\.freedesktop\.accounts\.change-own-password/, "dynos-settings", "change your password"],
    [/^org\.freedesktop\.accounts\.set-login-option/, "dynos-settings", "change the login screen"],
    [/^org\.freedesktop\.(accounts|home1)\./, "dynos-settings", "change the people who use this Mac"],
    [/^net\.reactivated\.fprint\./, "dynos-settings", "change the fingers for Touch ID"],
    [/^org\.opensuse\.cupspkhelper\./, "dynos-settings", "change the printers"],
    [/^org\.freedesktop\.color-manager\./, "dynos-settings", "install a color profile"],
    [/^org\.freedesktop\.login1\.(power-off|halt)/, "", "shut down this Mac, although an app asks it to wait"],
    [/^org\.freedesktop\.login1\.reboot/, "", "restart this Mac, although an app asks it to wait"],
    [/^org\.freedesktop\.login1\.(suspend|hibernate)/, "", "put this Mac to sleep, although an app asks it to wait"],
    [/^org\.freedesktop\.systemd1\./, "", "change what runs in the background"],
    [/^org\.freedesktop\.sysupdate1\./, "", "update this Mac"],
    [/^org\.t2\w+\./, "", "change how much power this Mac uses"],
    [/^org\.gnome\.Resources\./, "org.gnome.Resources", "stop something that belongs to the system"],
    [/^org\.gtk\.vfs\./, "org.dynos.Vault", "change files that belong to the system"],
    [/^id\.waydro\./, "", "set up apps for Android"]
]

// Names of parts, in the sentence of a program, that say nothing to a person.
var PARTS = /\b(system policy|policykit|polkit|systemd|daemon|networkmanager|udisks2?|dbus|d-bus|pkexec|superuser|super user|\w+\.(?:service|socket|timer|mount))\b|\$\(/i

function small(text) { return /^[A-Z][a-z]/.test(text) ? text.charAt(0).toLowerCase() + text.slice(1) : text }

// "Authentication is required to change the color of the case." -> "change the color of the case"
function wish(message) {
    var found = /^(?:Authentication|Privileges|Authorization|Permission) (?:is|are) (?:required|needed) to (.+?)[.\s]*$/i.exec(String(message || "").trim())
    if (!found || found[1].length > 90 || PARTS.test(found[1])) return ""
    return small(found[1].replace(/\s*\(?\/dev\/[\w\/-]+\)?/g, ""))
}

// The program that `pkexec` is to start with all rights: "Authentication is needed to run `/usr/bin/gparted' as the super user".
function program(actionId, message) {
    if (!/^org\.freedesktop\.policykit\.exec$/.test(actionId)) return ""
    var found = /[`'"\u2018\u201c](\/[^`'"\u2018\u2019\u201c\u201d]+)/.exec(String(message || ""))
    return found ? found[1] : ""
}

// { app: the .desktop file to ask for its name and picture, or "", program: a path when there may be no such file, what }
function of(actionId, message) {
    var path = program(actionId, message)
    if (path) return { app: path.replace(/^.*\//, ""), program: path, what: "make changes to this Mac" }
    for (var i = 0; i < KNOWN.length; ++i)
        if (KNOWN[i][0].test(actionId)) return { app: KNOWN[i][1], program: "", what: KNOWN[i][2] }
    return { app: "", program: "", what: wish(message) || "make changes to this Mac" }
}

// How it can be allowed. `other`: whose password it takes, when it is not that of the person who is there.
function how(touch, other) {
    if (other) return "Enter the password of " + other + " to allow this."
    return touch ? "Use Touch ID or enter your password to allow this." : "Enter your password to allow this."
}

// What the question says while it is asked: the sensor (packages/apps/touch/pam_dynos_touch.c, or pam_fprintd), the lock after
// too many wrong passwords, and whatever else. touch: whether a finger can be used now (undefined: as before), shake, note.
function heard(text, wrong) {
    var said = String(text || "").trim(), at
    if (/^Touch ID or password$|^(Place|Swipe|Put|Press) your .*(finger|thumb|hand)/i.test(said)) return { touch: true, shake: false, note: "" }
    if (/^Touch ID does not know|^Failed to match/i.test(said)) return { touch: true, shake: true, note: "Touch ID did not recognize the finger. Try again." }
    if (/^Touch ID could not read|finger.*(again|not centered|too short)|(again|too short).*finger/i.test(said)) return { touch: true, shake: false, note: "Lift the finger and touch again." }
    if (/^Touch ID is off|^Verification timed out|fingerprint.*(disconnected|unavailable)/i.test(said)) return { touch: false, shake: false, note: "" }
    if ((at = /^\(?(\d+) minutes? left to unlock/i.exec(said))) return { touch: undefined, shake: false, note: "Too many wrong passwords. Try again in " + at[1] + (at[1] === "1" ? " minute." : " minutes.") }
    if (/account is (temporarily )?locked/i.test(said)) return { touch: undefined, shake: false, note: "Too many wrong passwords. Try again later." }
    return { touch: undefined, shake: false, note: said }
}

// The word in the empty field.
function hint(prompt) {
    var said = String(prompt || "").replace(/[:\s]+$/, "")
    return said === "" || /password/i.test(said) ? "Password" : said
}

// Of those who may allow it: the person who is there, otherwise the first.
function chosen(identities, uid) {
    for (var i = 0; i < identities.length; ++i)
        if (!identities[i].isGroup && Number(identities[i].id) === uid) return identities[i]
    return identities.length ? identities[0] : null
}
