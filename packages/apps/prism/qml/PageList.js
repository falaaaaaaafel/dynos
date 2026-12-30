.pragma library
.import "Held.js" as Held

// Choosing among pages, as in any list: one, a few, or all between two. Gives the leaves that are chosen now.
function chosen(doc, i, modifiers) {
    const f = doc.folio, leaf = f.leafAt(i), was = doc.picks
    if (modifiers & (Qt.ControlModifier | Qt.MetaModifier)) { const base = was.length ? was : [f.currentLeaf]; return base.indexOf(leaf) >= 0 ? base.filter(l => l !== leaf) : base.concat([leaf]) }
    if (modifiers & Qt.ShiftModifier) { const from = f.current, all = []; for (let k = Math.min(from, i); k <= Math.max(from, i); ++k) all.push(f.leafAt(k)); return all }
    return []
}
function carried(doc, i) { const leaf = doc.folio.leafAt(i); return doc.picks.indexOf(leaf) >= 0 ? doc.picks.slice().sort((a, b) => doc.folio.indexOf(a) - doc.folio.indexOf(b)) : [leaf] }
// Pages let go between two others: moved inside a document, copied from another one or from files.
function dropped(doc, drop, at, may) {
    const mine = drop.formats.indexOf(Held.KIND) >= 0 && Held.folio !== null
    if (!may && !(mine && doc.folio.kind === "pictures")) { drop.accepted = false; return }
    if (mine && Held.folio === doc.folio) doc.folio.move(Held.leaves, at)
    else if (mine) doc.folio.insertFrom(Held.folio, Held.leaves, at, false)
    else if (drop.hasUrls) doc.folio.insertFiles(at, drop.urls)
    drop.accept(mine && Held.folio === doc.folio ? Qt.MoveAction : Qt.CopyAction)
}
