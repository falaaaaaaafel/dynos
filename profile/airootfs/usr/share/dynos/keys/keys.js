// The names of keys in what a page shows, as a Mac writes them: ⇧⌘P for "Ctrl+Shift+P". The fonts of the system do this already
// (sign-keys); this is for pages that bring fonts of their own, and for keys that stand apart, as in <kbd>Ctrl</kbd>+<kbd>Tab</kbd>.
// Firefox and Thunderbird run it as an actor (firefox/dynos.cfg), Chromium and what is built on it as an extension
// (extension/), apps made with Electron from their own archive (label-keys). It only changes the text of nodes that say Ctrl, never
// what someone writes or a program in an editor, and gives the old words back while something is copied.
// eslint-disable-next-line no-unused-vars
function dynosKeys(document, taken) {
  const { NodeFilter, MutationObserver } = document.defaultView
  const LETTER = "[A-Za-z0-9_\\u00c0-\\u2e7f]", KIND = { ctrl: "C", control: "C", "⌘\u2060": "C", shift: "S", "⇧": "S", alt: "A", "⌥": "A" }
  const ANY = /ctrl|control\s*\+|⌘\u2060/i
  const HELD = new RegExp(`(?<!${LETTER})(?:(?:ctrl|control|shift|alt)(?:[+-](?=\\S)|(?!${LETTER}))|(?:⌘\\u2060|⇧|⌥)(?:[+-](?=\\S))?)+`, "gi")

  // The same rules as in the fonts and in label-keys. `after` is what stands behind this text on the page.
  function mac(text, after = "") {
    return text.replace(HELD, (found, at) => {
      const parts = [...found.matchAll(/(ctrl|control|shift|alt|⌘\u2060|⇧|⌥)([+-]?)/gi)], kinds = new Set(parts.map(p => KIND[p[1].toLowerCase()]))
      if (parts.some(p => p[1].toLowerCase() === "control" && p[2] !== "+") || !kinds.has("C") && parts.some(p => p[2] !== "+")) return found
      let control = "⌘"
      if (kinds.has("C")) {
        let rest = (text.slice(at + found.length) + after).toLowerCase()
        const apart = /^ \+ ((?:(?:shift|alt) \+ )*)/.exec(rest), more = apart ? apart[1].match(/shift|alt/g) || [] : []      // "Ctrl + Shift + Tab"
        if (apart) rest = rest.slice(apart[0].length)
        const held = [...new Set([...kinds, ...more.map(k => KIND[k])])].filter(k => k !== "C").sort().join("")
        for (const [key, kind] of Object.entries(taken.app[held] || {}))
          if (taken.names[key].some(n => rest.startsWith(n) && !(/[a-z0-9]$/.test(n) && new RegExp("^" + LETTER).test(rest.slice(n.length))))) control = kind === "T" ? "⌃" : "⌥"
      }
      const signs = new Set([...kinds].map(k => ({ C: control, S: "⇧", A: "⌥" })[k]))
      return [..."⌃⌥⇧⌘"].filter(s => signs.has(s)).join("")
    })
  }
  if (!document.createTreeWalker) return mac      // for the test of the rules

  const NEVER = "script, style, noscript, textarea, pre, [contenteditable]:not([contenteditable=false]), [role=textbox], .CodeMirror, .cm-editor, .monaco-editor .view-lines, .ace_content, .xterm"
  const SHOWN = ["title", "placeholder", "data-tooltip", "data-tip", "data-title", "label"], SHOWING = SHOWN.map(a => `[${a}]`).join()
  const words = new Map(), roots = new WeakSet(), hosts = new Set()

  function put(node, now) {
    const old = node.nodeValue
    if (now !== old) { node.nodeValue = now; words.set(node, [old, now]) }
  }
  // <kbd>Ctrl</kbd> + <kbd>Shift</kbd> + <kbd>Tab</kbd>: what is held with it, and which key it is, stand in the words around it.
  function apart(node) {
    const walk = document.createTreeWalker(node.parentNode.parentNode || node.parentNode, NodeFilter.SHOW_TEXT), held = [node]
    let key = "k"
    for (const step of ["previousNode", "nextNode"]) {
      walk.currentNode = node
      while (held.length < 4 && walk[step]()) {
        const word = walk.currentNode.nodeValue.trim().replace(/^[+-](?=.)/, "")
        if (/^(shift|alt)$/i.test(word)) held.push(walk.currentNode)
        else if (!/^[+-]?$/.test(word)) { if (step === "nextNode") key = word; break }
      }
    }
    const others = held.slice(1).map(n => n.nodeValue.trim()), control = [...mac(["Ctrl", ...others, key].join("+"))]
    const free = control.slice(0, held.length).filter(s => !(s === "⇧" && others.some(o => /shift/i.test(o)) || s === "⌥" && others.some(o => /alt/i.test(o))))
    for (const n of held) put(n, n.nodeValue.replace(/ctrl/i, free[0] || "⌥").replace(/shift/i, "⇧").replace(/alt/i, "⌥"))
  }
  function rename(node) {
    if (!ANY.test(node.nodeValue) || !node.parentElement || node.parentElement.closest(NEVER)) return
    if (/^\s*ctrl\s*$/i.test(node.nodeValue)) apart(node)
    else put(node, mac(node.nodeValue))
  }
  function look(root) {
    if (root.nodeType === 3) return rename(root)
    if (root.nodeType !== 1 && root.nodeType !== 11) return
    if (ANY.test(root.textContent)) {
      const walk = document.createTreeWalker(root, NodeFilter.SHOW_TEXT), found = []
      while (walk.nextNode()) if (ANY.test(walk.currentNode.nodeValue)) found.push(walk.currentNode)
      found.forEach(rename)
    }
    if (root.nodeType === 1 && root.matches(SHOWING)) attributes(root)
    root.querySelectorAll(SHOWING).forEach(attributes)
    for (const each of root.nodeType === 1 ? [root, ...root.querySelectorAll("*")] : root.querySelectorAll("*")) open(each)
  }
  function attributes(element) {
    for (const name of SHOWN) {
      const old = element.getAttribute(name)
      if (old && ANY.test(old)) { const now = mac(old); if (now !== old) element.setAttribute(name, now) }
    }
  }
  function open(element) {                        // the inside of a component. It may be made after the element is there.
    const inside = element.openOrClosedShadowRoot || element.shadowRoot
    if (inside && !roots.has(inside)) { roots.add(inside); hosts.delete(element); watch(inside); look(inside) }
    else if (!inside && element.localName.includes("-")) hosts.add(element)
  }
  function changed(records) {
    const added = new Set()
    for (const r of records) {
      if (r.type === "childList") for (const node of r.addedNodes) added.add(node)
      else if (r.type === "attributes") attributes(r.target)
      else if (words.get(r.target)?.[1] !== r.target.nodeValue) rename(r.target)
    }
    for (const node of added) if (!added.has(node.parentNode)) look(node)
    for (const host of hosts) if (host.shadowRoot || host.openOrClosedShadowRoot) open(host); else if (!host.isConnected) hosts.delete(host)
    if (words.size > 2000) for (const node of words.keys()) if (!node.isConnected) words.delete(node)
  }
  function watch(root) { new MutationObserver(changed).observe(root, { subtree: true, childList: true, characterData: true, attributes: true, attributeFilter: SHOWN }) }

  // Copied text is what the page wrote: the old words come back for that moment, and what is chosen stays chosen.
  document.addEventListener("copy", () => {
    const chosen = document.getSelection(), shown = []
    if (!chosen || chosen.isCollapsed || !words.size) return
    const ends = [chosen.anchorNode, chosen.anchorOffset, chosen.focusNode, chosen.focusOffset]
    for (const [node, [old, now]] of words) if (node.nodeValue === now && chosen.containsNode(node, true)) shown.push([node, old, now])
    if (!shown.length) return
    const swap = which => {
      const place = (node, at) => { const s = shown.find(s => s[0] === node); return !s ? at : at === 0 ? 0 : at >= (which === 1 ? s[2] : s[1]).length ? s[which].length : Math.min(at, s[which].length) }
      const [a, b, c, d] = [ends[0], place(ends[0], ends[1]), ends[2], place(ends[2], ends[3])]
      for (const s of shown) s[0].nodeValue = s[which]
      chosen.setBaseAndExtent(a, b, c, d)
      ends[1] = b; ends[3] = d
    }
    swap(1)
    document.defaultView.setTimeout(() => swap(2), 0)
  }, true)

  watch(document)
  if (document.documentElement) look(document.documentElement)
  document.defaultView.addEventListener("load", () => changed([]), { once: true })
  return mac
}
