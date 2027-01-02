.pragma library

// How much colour of its own the glass has. One number says it, `clearness` in desktop.json:
//   0   like milk or smoke
//   1   no more than what text on it needs, whatever is behind
//   2   none at all: what is behind is seen as it is, and text on it may be hard to read there

function bare(clearness) { return Math.max(0, Math.min(1, clearness - 1)) }

// For the compositor (Glass.hpp: 1.1 is no colour of its own), from a pane that is `clear` at a clearness of 1.
function clear(clearness, most) {
    const all = most === undefined ? 1 : most, free = bare(clearness)
    return Number((all * Math.max(0, Math.min(1, clearness)) * (1 - free) + 1.1 * free).toFixed(4))
}

// The contrast that is kept, from the one that the text needs to 1, which asks for nothing. Even steps for the eye.
function contrast(needed, clearness) { return Number(Math.pow(needed, 1 - bare(clearness)).toFixed(4)) }
