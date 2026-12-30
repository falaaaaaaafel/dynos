#!/usr/bin/env python3
"""Uses an app as a person with a screen reader does: finds what it shows by its name, presses it, writes into it (AT-SPI).
usage: ui.py tree APP | press APP NAME [ROLE] | write APP NAME TEXT | wait APP NAME [SECONDS] | has APP NAME | apps
NAME is a regular expression; APP the name of the program on the accessibility bus."""
import re, sys, time
import gi
gi.require_version("Atspi", "2.0")
from gi.repository import Atspi


def apps():
    desk = Atspi.get_desktop(0)
    return [a for a in (desk.get_child_at_index(i) for i in range(desk.get_child_count())) if a]


def walk(thing, depth=0):
    yield thing, depth
    if depth > 60: return
    try: many = thing.get_child_count()
    except Exception: return
    for i in range(min(many, 400)):
        try: child = thing.get_child_at_index(i)
        except Exception: continue
        if child: yield from walk(child, depth + 1)


def told(thing):
    try:
        name = thing.get_name() or ""
        if not name:
            by = [r.get_target(0).get_name() for r in thing.get_relation_set() if r.get_relation_type() == Atspi.RelationType.LABELLED_BY]
            name = (by + [""])[0] or ""
        return thing.get_role_name(), name
    except Exception: return "", ""


def on(thing):
    try: s = thing.get_state_set(); return s.contains(Atspi.StateType.SHOWING)
    except Exception: return False


def text(thing):
    try: return Atspi.Text.get_text(thing, 0, min(Atspi.Text.get_character_count(thing), 200))
    except Exception: return ""


def acts(thing):
    try: return [thing.get_action_name(i) for i in range(thing.get_n_actions())]
    except Exception: return []


def find(app, name, role=None, seconds=8, need=None):
    end = time.time() + seconds
    while True:
        for a in apps():
            if not re.search(app, a.get_name() or "", re.I): continue
            for t, _ in walk(a):
                r, n = told(t)
                if (re.search(name, n) or not n and re.search(name, text(t) or "\0")) and (not role or re.fullmatch(role, r)) and on(t) and (not need or need(t)): return t
        if time.time() > end: return None
        time.sleep(0.4)


def main():
    what, *rest = sys.argv[1:]
    if what == "apps": print([a.get_name() for a in apps()]); return 0
    if what == "tree":
        for a in apps():
            if re.search(rest[0], a.get_name() or "", re.I):
                for t, d in walk(a):
                    r, n = told(t); w = text(t)
                    if n or w or acts(t): print("  " * d + f"{r}: {n!r}" + (f" text={w!r}" if w and w != n else "") + (f" {acts(t)}" if acts(t) else "") + ("" if on(t) else " (hidden)"))
        return 0
    if what in ("wait", "has"):
        return 0 if find(rest[0], rest[1], None, float(rest[2]) if len(rest) > 2 else (20 if what == "wait" else 0)) else 1
    if what == "press":
        t = find(rest[0], rest[1], rest[2] if len(rest) > 2 else None, 8, lambda t: acts(t))
        if not t: print("not there:", rest[1]); return 1
        print("pressed", told(t), Atspi.Action.do_action(t, 0)); return 0
    if what == "write":
        t = find(rest[0], rest[1], None, 8, lambda t: t.get_editable_text_iface() if hasattr(t, "get_editable_text_iface") else True)
        if not t: print("not there:", rest[1]); return 1
        print("wrote", told(t), Atspi.EditableText.set_text_contents(t, rest[2])); return 0


sys.exit(main())
