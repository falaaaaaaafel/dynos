.pragma library

// What the user does in RoomScene.qml, by name: [[seconds, what]…].
function type(t, text) { return [t, function (room, stage) { stage.type(text) }] }
function keys(t, key) { return [t, function (room, stage) { stage.keys(key) }] }
function act(t, id, value) { return [t, function (room) { room.run(id, value) }] }
// From the key to the letter on the page, with the cursor behind it: 40 times, and what it took on average.
function typing() {
    var all = [], late = false, steps = [[1.0, function (room, stage) {
        var term = room.pane.term
        term.goalChanged.connect(function () { if (all.length) { all[all.length - 1].done = Date.now(); late = late || term.cursorAt.x !== term.goal.x } })
    }]]
    for (var i = 0; i < 40; ++i) steps.push([1.2 + i * 0.05, function (room, stage) { all.push({ began: Date.now() }); stage.type("a") }])
    steps.push([3.4, function (room, stage) {
        var took = all.map(function (a) { return a.done - a.began })
        stage.say("key to page: " + took.reduce(function (a, b) { return a + b }, 0) / took.length + " ms on average, " + Math.max.apply(null, took) + " ms at most, " + (late ? "the cursor came later" : "the cursor always at once"))
    }])
    return steps
}
var PLAYS = {
    one: [type(1.0, "ls -G /\n"), type(1.6, "printf 'one\\ntwo\\n'; false\n"), type(2.2, "echo 12.5 kg")],
    panes: [type(0.8, "ls /\n"), keys(1.2, "⌘D"), type(2.0, "cal\n"), keys(2.4, "⇧⌘D"), type(3.2, "ls /usr\n"), keys(3.6, "⌘T"), keys(4.0, "⌘T"), keys(4.2, "⌘1")],
    menu: [type(0.8, "ls /\n"), keys(1.2, "⌘T"), keys(1.6, "⌘1"), [2.0, function (room, stage) { stage.click(room.width - 30, 26) }], [2.4, function (room, stage) { stage.keys("↓"); stage.keys("↓"); stage.keys("→") }]],
    find: [type(0.8, "seq 1 400\n"), keys(1.4, "⌘F"), type(1.6, "39"), keys(2.0, "↩"), keys(2.2, "↩")],
    palette: [type(0.8, "ls /\n"), type(1.2, "echo hello\n"), keys(1.6, "⇧⌘P"), type(2.0, "")],
    sift: [type(0.8, "ls /\n"), keys(1.6, "⇧⌘P"), type(2.0, "spl")],
    settings: [type(0.8, "ls /\n"), keys(1.4, "⌘,")],
    paste: [type(0.8, "ls /\n"), [1.4, function (room) { room.pane.paste("echo one\necho two\nrm -r build") }]],
    heat: [act(0.2, "warmth"), type(0.8, "yes > /dev/null\n"), [2, function (room, stage) { stage.say("warmth " + room.settings.warmth + " " + room.pane.set.warmth + " " + room.pane.visible + " load " + room.pane.session.load) }]],
    screen: [type(0.6, "clear; python3 " + "$SCENES/monitor.py\n")],
    theme: [act(0.2, "theme", "Gruvbox"), type(0.8, "ls /\n"), act(1.2, "strip")],
    clear: [type(0.8, "ls -l /\n"), keys(1.6, "⌘K")],
    select: [type(0.8, "printf 'distance 42 km, see https://example.org/a_(b).\\n'\n"), [1.6, function (room, stage) { stage.mouse("press", 90, 88); stage.mouse("release", 90, 88); stage.mouse("press", 130, 88); stage.mouse("double", 130, 88); stage.mouse("release", 130, 88) }]],
    many: [keys(0.4, "⌘T"), keys(0.5, "⌘T"), keys(0.6, "⌘T"), keys(0.7, "⌘T"), keys(0.8, "⌘T"), type(1.4, "cd /usr/share\n"), keys(1.7, "⌘2"), type(2.0, "cd /tmp; false\n")],
    fly: [type(0.8, "echo a long line to walk through with the keys"), keys(1.6, "⌃A")],
    drag: [keys(0.4, "⌘T"), keys(0.5, "⌘T"), type(0.9, "cd /tmp\n"),
        [1.4, function (room, stage) { stage.mouse("press", 520, 26); for (var x = 520; x > 300; x -= 20) stage.mouse("move", x, 26) }], [1.7, function (room, stage) { stage.mouse("move", 250, 30); stage.mouse("move", 260, 90) }], [2.0, function (room, stage) { stage.mouse("move", 330, 110) }]],
    bell: [type(0.8, "printf '\\a'\n")],
    fold: [type(0.6, "seq 1 9; date +%Y\n"), type(0.9, "seq 20 24\n"), [1.5, function (room, stage) { stage.click(9, 72) }]],
    page: [type(0.6, "seq 1 3000\n"), [1.4, function (room, stage) { for (var i = 0; i < 6; ++i) stage.wheel(300, 300, 60) }]],
    light: [type(0.8, "clear; spectrum\n")],
    failed: [[0.4, function (room) { room.newTab({ tree: { folder: "", command: ["/bin/sh", "-c", "echo building; sleep 0.2; exit 3"] } }) }]],
    inner: [type(0.6, "for i in {1..60}; do echo \"$i  a line that is as long as the window is wide, and then goes on a little more to fill it up to the edge\"; done\n")],
    flood: [type(0.8, "time cat $FLOOD\n")],      // SIZE=1660x1212 has 200 × 60 letters
    fill: [type(0.8, "python3 $SCENES/fill.py\n")],
    typing: typing(),
    context: [type(0.8, "echo it weighs 12.5 kg\n"), [1.6, function (room, stage) { stage.click(room.width * 0.14, 88, 0, 2) }]]
}
