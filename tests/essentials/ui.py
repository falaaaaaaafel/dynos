"""Uses an app as a person does who cannot see it: finds things by their names (AT-SPI), presses them, and takes the pointer or the
keyboard of sway where that is not enough."""
import json, re, subprocess, time
import gi
gi.require_version("Atspi", "2.0")
from gi.repository import Atspi


def sh(*words, **more): return subprocess.run(words, capture_output=True, text=True, **more).stdout.strip()
def sway(*words): return sh("swaymsg", *words)
# A new keyboard comes with each call: an app needs a moment before it hears the first key.
def key(*words): subprocess.run(["wtype", "-s", "250", *words]); time.sleep(0.5)
def write(text): subprocess.run(["wtype", "-s", "250", "-d", "15", text]); time.sleep(0.6)


def windows():
    found = []
    def walk(node):
        if node.get("pid") and (node.get("app_id") or node.get("window_properties")): found.append(node)
        for child in node.get("nodes", []) + node.get("floating_nodes", []): walk(child)
    walk(json.loads(sway("-t", "get_tree", "-r")))
    return found


def children(thing):
    try: many = min(thing.get_child_count(), 500)
    except Exception: return
    for i in range(many):
        try: child = thing.get_child_at_index(i)
        except Exception: continue
        if child: yield child


def walk(thing, depth=0):
    yield thing, depth
    if depth < 70:
        for child in children(thing): yield from walk(child, depth + 1)


def role(thing):
    try: return thing.get_role_name() or ""
    except Exception: return ""


def text(thing):
    try: return Atspi.Text.get_text(thing, 0, min(Atspi.Text.get_character_count(thing), 400)) or ""
    except Exception: return ""


def name(thing):
    try:
        said = thing.get_name() or ""
        if not said:
            for relation in thing.get_relation_set():
                if relation.get_relation_type() == Atspi.RelationType.LABELLED_BY: said = relation.get_target(0).get_name() or ""
        return said
    except Exception: return ""


def state(thing, what):
    try: return thing.get_state_set().contains(getattr(Atspi.StateType, what))
    except Exception: return False


def actions(thing):
    try: return [thing.get_action_name(i) for i in range(thing.get_n_actions())]
    except Exception: return []


def apps():
    desk = Atspi.get_desktop(0)
    return [a for a in children(desk) if "portal" not in (a.get_name() or "")]


def everything(app="."):
    for a in apps():
        if re.search(app, a.get_name() or "", re.I): yield from walk(a)


def find(what, kind=None, seconds=10, app=".", need=None):
    end = time.time() + seconds
    while True:
        for thing, _ in everything(app):
            if kind and not re.fullmatch(kind, role(thing)): continue
            if (re.search(what, name(thing)) or re.search(what, text(thing) or "\0")) and state(thing, "SHOWING") and (not need or need(thing)): return thing
        if time.time() > end: return None
        time.sleep(0.3)


def inside(thing, kind):
    while thing and role(thing) != kind: thing = thing.get_parent()
    return bool(thing)


def press(what, kind=None, seconds=10, app=".", within=None):
    """Activates the first thing with this name that can be activated; `within` a question, when the same words stand behind it."""
    thing = find(what, kind, seconds, app, lambda t: any(a in ("click", "activate", "toggle", "press") for a in actions(t)) and (not within or inside(t, within)))
    if not thing: print("INFO   not there to press:", what); return False
    all_ = actions(thing); at = next(i for i, a in enumerate(all_) if a in ("click", "activate", "toggle", "press"))
    done = Atspi.Action.do_action(thing, at); time.sleep(0.8)
    return done


def place(thing):
    """Where it is on the screen: its place in the window, and the window's from the compositor."""
    r = Atspi.Component.get_extents(thing, Atspi.CoordType.WINDOW); top = thing
    while role(top) not in ("frame", "dialog", "window", "alert", "application") and top.get_parent(): top = top.get_parent()
    pid = thing.get_process_id(); mine = [w for w in windows() if w["pid"] == pid] or windows()
    w = next((w for w in mine if w["focused"]), mine[-1])["rect"]
    return w["x"] + r.x + r.width / 2, w["y"] + r.y + r.height / 2


def point(x, y, button="button1", times=1):
    sway("seat", "seat0", "cursor", "set", str(int(x)), str(int(y))); time.sleep(0.3)
    for _ in range(times): sway("seat", "seat0", "cursor", "press", button); sway("seat", "seat0", "cursor", "release", button); time.sleep(0.08)
    time.sleep(0.4); sway("seat", "seat0", "cursor", "set", "1279", "799"); time.sleep(0.6)       # into the corner: nothing stays lit under it


def click(what, kind=None, seconds=10, app=".", times=1):
    thing = find(what, kind, seconds, app)
    if not thing: print("INFO   not there to click:", what); return False
    point(*place(thing), times=times); return True


def step(what):
    """To it with Tab and the arrows, then Return, as without a mouse."""
    before = None
    for _ in range(50):
        at = next((t for t, _ in everything() if state(t, "FOCUSED") and role(t) not in ("frame", "window", "dialog", "application")), None)
        inside = [name(t) for t, _ in walk(at)] if at else []
        if len(inside) < 16 and any(re.search(what, n) for n in inside): key("-k", "Return"); return True
        key("-k", "Down" if at and before != inside and re.search("list|row|cell", role(at)) else "Tab"); before = inside
    return False


def go(what, then, kind=None):
    """To the page that shows `then`: with the mouse, and if that does not get there, with the keyboard."""
    for way, how in ((lambda: click(what, kind, 4), "mouse"), (lambda: step(what), "keyboard")):
        if way() and find(then, seconds=5): print(f"INFO   to {then} with the {how}"); return True
    print("INFO   does not get to", then); return False


def tree(app="."):
    rows = []
    for thing, depth in everything(app):
        n, w, a = name(thing), text(thing), [x for x in actions(thing) if "." not in x]
        if (n or w or a) and state(thing, "SHOWING"): rows.append("  " * min(depth, 30) + f"{role(thing)}: {n!r}" + (f" text={w[:120]!r}" if w and w != n else "") + (f" {a}" if a else ""))
    return "\n".join(rows)
