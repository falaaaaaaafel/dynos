// The window buttons of apps made with Electron. Every window of dynOS has its three lights (Lights.hpp), so a second set that the app
// draws on the right says the same twice. The rest of the app's own bar, its menus and its search, stays. label-keys puts this before
// each such app, when it is installed. Nothing here may ever keep an app from starting.
;(() => {
  const fs = require("fs"), path = require("path"), Module = require("module"), electron = require("electron")
  // Code and what is made from it (VSCodium, Cursor …) has a setting for it. Whoever chose one of the two already keeps it.
  try {
    const made = JSON.parse(fs.readFileSync(path.join(__dirname, "product.json"), "utf8"))
    const elsewhere = process.env.VSCODE_PORTABLE || process.env.VSCODE_APPDATA || process.argv.some(a => a.startsWith("--user-data-dir"))
    if (made.nameShort && made.dataFolderName && made.applicationName && !elsewhere) {
      const file = path.join(electron.app.getPath("appData"), made.nameShort, "User", "settings.json"), LINE = '"window.controlsStyle": "hidden"'
      const text = fs.existsSync(file) ? fs.readFileSync(file, "utf8") : ""
      const begins = /^\uFEFF?(?:\s|\/\/.*|\/\*[^]*?\*\/)*\{/.exec(text)      // it may have comments
      if (!text.trim()) { fs.mkdirSync(path.dirname(file), { recursive: true }); fs.writeFileSync(file, `{\n    ${LINE}\n}\n`) }
      else if (begins && !/"window\.(controlsStyle|titleBarStyle)"/.test(text)) {
        const rest = text.slice(begins[0].length), none = /^(?:\s|\/\/.*|\/\*[^]*?\*\/)*\}/.test(rest)
        fs.writeFileSync(file, `${begins[0]}\n    ${LINE}${none ? "\n" : ","}${rest}`)
      }
    }
  } catch {}
  // Others ask Electron to lay buttons over their page.
  try {
    const Window = electron.BrowserWindow, draw = Window.prototype.setTitleBarOverlay
    if (draw) Window.prototype.setTitleBarOverlay = function (...how) { try { return draw.apply(this, how) } catch {} }   // it fails where there are none
    const bare = new Proxy(Window, { construct(target, [how, ...more], as) {
      if (how && how.titleBarOverlay) { how = { ...how, frame: false }; delete how.titleBarOverlay }
      return Reflect.construct(target, [how, ...more], as === bare ? target : as)
    } })
    const ours = new Proxy(electron, { get: (all, name) => name === "BrowserWindow" ? bare : all[name] }), load = Module._load
    Module._load = function (name, ...more) { return name === "electron" || name === "electron/main" ? ours : load.call(this, name, ...more) }
  } catch {}
})()
