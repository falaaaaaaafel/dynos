.pragma library

// When a hot corner does what it is for. The pointer has to rest in it for a moment, and it does so once until the pointer has left. Dwell and
// guards go by Tepi (MIT, R. Revaldo Vabiansyah).

const DWELL = 300                         // ms in the corner
const SUDDEN = 250                        // ms: what was over the corner went, or a window was let go of there. The pointer did not go to it then

// May corners act at all? Not over an app that fills the screen: games push the pointer into corners. `over`: they may there too.
function open(windows, desktop, over) { return over === true || !windows.some(w => w.workspace.id === desktop && w.fullscreen > 1) }

// The dwell is over: does it act? `came`: when the pointer came in. `laid`: when something over the corner last went away.
function acts(inside, free, came, laid) { return inside && free && Math.abs(came - laid) > SUDDEN }
