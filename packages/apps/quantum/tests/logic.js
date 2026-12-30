.import "tree.js" as Tree
.import "actions.js" as Actions
.import "themes.js" as Themes
.import "units.js" as Units

// The scripts of the window, for logic_test.cpp. Gives back what is wrong, and how much was looked at.
function run() {
    var wrong = [], count = 0
    function is(seen, wanted, what) {
        ++count
        if (JSON.stringify(seen) !== JSON.stringify(wanted)) wrong.push(what + ": " + JSON.stringify(seen) + ", wanted " + JSON.stringify(wanted))
    }

    // ---- panes: a hundred random splits and closings leave no gap, no overlap and no pane behind
    var seed = 7, next = 1, tree = Tree.leaf(1), alive = [1]
    function chance(n) { seed = (seed * 16807) % 2147483647; return seed % n }
    for (var i = 0; i < 100; ++i) {
        var id = alive[chance(alive.length)]
        if (alive.length > 1 && chance(5) < 2) { tree = Tree.without(tree, id); alive.splice(alive.indexOf(id), 1) }
        else { tree = Tree.split(tree, id, chance(2) === 1, ++next); alive.push(next) }
        var all = Tree.layout(tree, 0, 0, 2000, 1500, 1), area = 0
        for (var p in all.panes) area += all.panes[p].width * all.panes[p].height
        all.bars.forEach(function (b) { area += b.width * b.height })
        is(area, 2000 * 1500, "area after step " + i)
        is(Tree.panes(tree).sort(), alive.slice().sort(), "panes after step " + i)
    }
    is(Tree.without(Tree.leaf(1), 1), null, "the last pane")
    var three = Tree.split(Tree.split(Tree.leaf(1), 1, true, 2), 2, true, 3) // 1 | 2 | 3
    var even = Tree.layout(Tree.equal(three), 0, 0, 302, 100, 1).panes
    is([even[1].width, even[2].width, even[3].width], [100, 100, 100], "equal sizes")
    var cross = Tree.layout(Tree.split(Tree.split(Tree.leaf(1), 1, true, 2), 2, false, 3), 0, 0, 201, 201, 1).panes // 1 | 2 over 3
    is([Tree.beside(cross, 1, 1, 0), Tree.beside(cross, 3, 0, -1), Tree.beside(cross, 3, -1, 0), Tree.beside(cross, 1, -1, 0)], ["2", "2", "1", null], "neighbours")
    is(Tree.layout(Tree.withShare(three, "b", 0.25), 0, 0, 402, 10, 0).panes[2].width, 50, "a bar that was moved")

    // ---- menus: no key twice, everything has a name
    var state = { profiles: ["Work"], servers: ["lab"], closed: true, panes: 3, tabs: ["a", "b", "c", "d", "e", "f", "g", "h", "i", "j"], current: 1, selected: true, themes: Themes.names(), theme: "Newton" }
    var flat = Actions.flat(Actions.menus(state)), keys = flat.map(function (a) { return a.key }).filter(function (k) { return k })
    is(keys.filter(function (k, i) { return keys.indexOf(k) !== i }), [], "keys that are given twice")
    is(flat.filter(function (a) { return !a.label || /Ctrl|Control/.test(a.label + a.key) }), [], "names")
    is(flat.filter(function (a) { return a.key === "⌘9" })[0].value, 9, "⌘9 is the last tab")
    is(keys.filter(function (k) { return !Actions.KEYED.some(function (a) { return a.key === k }) }), [], "keys without a shortcut")

    // ---- colours: letters can be read on their ground
    function light(hex) {
        var c = [1, 3, 5].map(function (at) { var v = parseInt(hex.substr(at, 2), 16) / 255; return v <= 0.04045 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4) })
        return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]
    }
    function contrast(a, b) { var x = light(a), y = light(b); return (Math.max(x, y) + 0.05) / (Math.min(x, y) + 0.05) }
    Themes.names().forEach(function (name) {
        [true, false].forEach(function (dark) {
            var t = Themes.find(name, dark)
            is([t.named.length, [t.text, t.ground, t.cursor, t.selection, t.hit, t.current].concat(t.named).every(function (c) { return /^#[0-9a-f]{6}$/.test(c) })], [16, true], name)
            is(contrast(t.text, t.ground) > 4, true, name + ": text on its ground")
            if (name === "Newton") for (var i = 1; i < 7; ++i) is(contrast(t.named[i], t.ground) > 4.5, true, "Newton, colour " + i)
        })
        is(Themes.isDark(Themes.find(name, true)), true, name + " is dark by night")
    })

    // ---- units
    function to(text, unit) { return Units.others(text).filter(function (o) { return o.unit === unit }).map(function (o) { return o.text })[0] }
    is([to("12.5 kg", "g"), to("5 km", "m"), to("100 °C", "K"), to("−40 °C", "°F")], ["12500 g", "5000 m", "373.15 K", "-40 °F"], "conversions")
    is([Units.others("12"), Units.others("kg"), Units.others("12 apples"), Units.others("")], [[], [], [], []], "no number with a unit")
    return { wrong: wrong, count: count }
}
