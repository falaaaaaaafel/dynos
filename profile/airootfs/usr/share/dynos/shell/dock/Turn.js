.pragma library

// A wheel tells of 120 for each notch, a trackpad of many small parts. Whole notches are counted, and the rest is kept for the next one.
const NOTCH = 120
function turned(rest, delta) {
    const sum = rest * delta < 0 ? delta : rest + delta // the other way begins at once
    const steps = Math.trunc(sum / NOTCH)
    return { steps: steps, rest: sum - steps * NOTCH }
}
