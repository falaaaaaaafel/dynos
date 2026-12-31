import QtQuick
import "../vault" as V

// How Photon behaves (⌘,). What is chosen counts at once, in every window.
V.Sheet {
    id: sheet
    required property var theatre
    readonly property var prefs: theatre.prefs
    wide: 460
    title: "Settings"
    buttons: [{ id: "", label: "Done", accent: true }]
    onPressed: open = false
    onCancelled: open = false

    component Tick: V.Check { look: sheet.look; width: parent.width }
    Room {
        sheet: sheet
        Tick { text: "Play as soon as something is opened"; on: sheet.prefs.starts; onToggled: on => sheet.theatre.prefer({ starts: on }) }
        Tick { text: "Go on where a film was left"; on: sheet.prefs.resumes; onToggled: on => sheet.theatre.prefer({ resumes: on }) }
        Tick { text: "Open the other films of the folder too"; on: sheet.prefs.folder; onToggled: on => sheet.theatre.prefer({ folder: on }) }
        Tick { text: "Give the window the shape of the film"; on: sheet.prefs.shapes; onToggled: on => sheet.theatre.prefer({ shapes: on }) }
        Tick { text: "Show how loud the film is in the time line"; on: sheet.prefs.curve; onToggled: on => sheet.theatre.prefer({ curve: on }) }
        Tick { text: "Volume up to 200 %, with a limiter"; on: sheet.prefs.loud; onToggled: on => sheet.theatre.prefer({ loud: on }) }
        Tick { text: "Close the window when the film is over"; on: sheet.prefs.closes; onToggled: on => sheet.theatre.prefer({ closes: on }) }
        Item { width: 1; height: 2 }
        Tick { text: "Private: remember nothing until Photon is closed"; on: photon.isPrivate; onToggled: on => photon.isPrivate = on }
    }
}
