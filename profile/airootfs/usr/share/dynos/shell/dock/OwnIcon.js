.pragma library

// Icons that somebody chose for an app: { app: file }. The files lie in a folder of dynOS and were made by own-icon; what else the settings may
// name is not ours, and is neither shown nor deleted.
function of(all, id, folder) {
    const file = all && typeof all === "object" ? all[id] : ""
    return typeof file === "string" && file.startsWith(folder + "/") && !/\/|^\.+$/.test(file.slice(folder.length + 1)) && file.endsWith(".png") ? file : ""
}
function set(all, id, file) { const out = Object.assign({}, all && typeof all === "object" ? all : {}); if (file) out[id] = file; else delete out[id]; return out }
function words(code) { return code === 3 ? ["No picture was copied", "Copy a picture or a picture file first, then choose this again."] : ["This picture can’t be an icon", "Try another one, such as a PNG or an SVG."] }
