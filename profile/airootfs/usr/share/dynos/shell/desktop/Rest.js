.pragma library

// Which apps nobody has touched for a while. state: { pid: { at: when it was used last, front, rested, again, tries } }, kept between
// the calls. windows: as the compositor lists them, active: the address of the one in front. Gives the processes whose turn it is.
// Who was in front at the last look was used until this one, so a look at every change of the front is enough.
function look(state, windows, active, now, after) {
    const there = {}
    for (const w of windows) if (w.pid > 0) there[w.pid] = there[w.pid] || w.address === active
    for (const pid in state) if (!(pid in there)) delete state[pid]
    for (const pid in there) {
        const was = state[pid]
        if (there[pid] || !was || was.front) state[pid] = { at: now, front: there[pid], rested: false, again: 0, tries: 0 }
        else { was.at = Math.min(was.at, now); was.again = Math.min(was.again, now + after) } // the clock was set back
    }
    return waiting(state).filter(pid => turn(state[pid], after) <= now).sort((a, b) => state[a].at - state[b].at)
}
function waiting(state) { return Object.keys(state).filter(pid => !state[pid].front && !state[pid].rested) }
function turn(one, after) { return Math.max(one.at + after, one.again) }
// How long until it is the next one's turn; -1: nobody waits.
function wait(state, now, after) { const all = waiting(state).map(pid => turn(state[pid], after) - now); return all.length ? Math.max(0, Math.min(...all)) : -1 }
// It works at the moment: asked again in a minute, then in two, four ... Music may play for hours.
function later(one, now, after) { one.again = now + Math.min(after, 60000 * 2 ** one.tries++) }
// The others: an app that was started out of one of them lies in the same group.
function used(state, now, after) { return Object.keys(state).filter(pid => state[pid].front || now - state[pid].at < after) }
