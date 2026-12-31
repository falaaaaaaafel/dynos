.pragma library

// Pages that are being dragged from one place to another inside Prism. Other apps get a file, see Prism.dragged.
const KIND = "application/x-dynos-prism"
var folio = null
var leaves = []
function take(from, which) { folio = from; leaves = which }
function drop() { folio = null; leaves = [] }
