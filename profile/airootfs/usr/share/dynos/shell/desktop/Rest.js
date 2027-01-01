.pragma library

// Which apps nobody has touched for a while. state: { pid: { at: when it was used last, rested } }, kept between the calls.
// windows: as the compositor lists them, active: the address of the one in front. Gives the processes whose turn it is.
function look(state, windows, active, now, after) {
    const there = {}
    for (const w of windows) if (w.pid > 0) there[w.pid] = there[w.pid] || w.address === active
    for (const pid in state) if (!(pid in there)) delete state[pid]
    for (const pid in there) if (there[pid] || !state[pid]) state[pid] = { at: now, rested: false }
    return Object.keys(there).filter(pid => !state[pid].rested && now - state[pid].at >= after).sort((a, b) => state[a].at - state[b].at)
}
// The others: an app that was started out of one of them lies in the same group.
function used(state, now, after) { return Object.keys(state).filter(pid => now - state[pid].at < after) }
