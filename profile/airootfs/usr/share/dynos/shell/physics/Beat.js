.pragma library

// The one clock of everything that moves. The screen shows its pictures at even distances, but the moment at which a program gets to
// draw one wanders by several milliseconds, and every FrameAnimation measures that anew for itself. Whoever goes by such times moves
// in uneven steps, and two halves of one movement are at different times in the same picture. So the time of a movement is counted in
// pictures: each one is a whole number of refreshes after the last, and it is the same one for all.
//
// With several windows Qt does not wait for the screen, it ticks every 16 ms: twice within one picture, now and then. A window that
// says when it draws (`drawn`) puts that right: a second tick before the next picture is no time at all.
const RATES = [48, 50, 60, 72, 75, 90, 100, 120, 144, 165, 240]
const LATE = 0.7                          // so much of a picture has to be missing before it counts as one that was left out
const DEAF = 3                            // ticks without a picture: nobody tells us, then the ticks themselves are counted
const REST = 100                          // ms without a tick: everything stood still

let picture = 0, step = 1 / 60, period = 1 / 60, behind = 0, owed = 0, seen = []
let shown = 0, counted = 0, unheard = DEAF, at = 0, whole = 1, ticked = 0

// A thing that moves asks once in every tick, with the number that it got the last time and the seconds since then (0 = it has only
// just set off). It gets the number of this tick. The first to come a second time opens the next one.
function next(last, seconds) {
    if (last !== picture) return picture
    const time = Date.now(), first = time - ticked > REST
    ticked = time
    if (first) {                          // no window has drawn since, for nothing moved: it is this step that makes one draw
        counted = shown
        if (unheard < DEAF) unheard = 0
        step = period
    } else if (shown !== counted) {
        counted = shown; unheard = 0
        step = whole * period
    } else if (unheard < DEAF && ++unheard < DEAF)
        step = 0
    else
        step = pictures(seconds) * period
    return ++picture
}
function now() { return picture }         // for what sets off
function shows() { return shown }         // how many pictures were drawn so far
function seconds() { return step }        // how much time this tick is after the last
function one() { return period }          // and how much one picture is after the last

// A window draws, at this time in milliseconds, with the number that it got the last time. Several draw for the same picture: the
// first to draw a second time opens the next one.
function drawn(last, time) {
    if (last !== shown) return shown
    const took = (time - at) / 1000
    at = time
    whole = pictures(took < 0.2 ? took : 0)
    return ++shown
}

// How many refreshes a picture is after the last. One that was left out now and then is no reason to leap: the movement goes on in
// even steps, a picture later. Only when many are missing does it take longer ones, so that it is not slow on a busy computer. And
// never more than two: after a standstill it goes on from where it was seen.
function pictures(took) {
    if (took <= 0) return 1
    learn(took)
    const due = behind + took / period, all = Math.max(1, Math.floor(due + 1 - LATE))
    behind = 0.9 * Math.max(-0.5, Math.min(LATE, due - all))
    owed = 0.9 * owed + Math.min(1, all - 1)
    if (owed < 1.5) return 1
    owed--
    return 2
}

// How often the screen is refreshed, by what most pictures took. It is believed when half a second says so.
function learn(took) {
    seen.push(took)
    if (seen.length < 31) return
    const middle = 1 / seen.sort((a, b) => a - b)[15], rate = RATES.reduce((a, b) => Math.abs(b / middle - 1) < Math.abs(a / middle - 1) ? b : a)
    seen = []
    if (Math.abs(middle * period - 1) > 0.15 && Math.abs(rate / middle - 1) < 0.05) { period = 1 / rate; behind = 0 }
}
