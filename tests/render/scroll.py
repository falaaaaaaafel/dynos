#!/usr/bin/env python3
"""A window with a long list that scrolls without a pause, and an app that has some work to do for every picture. Writes when each of its
pictures reached the screen, as the window manager says it (microseconds, one in a line).
    scroll.py SECONDS FILE [MILLISECONDS]       the work for each picture, in time of the processor
    scroll.py open                              only opens, and says how long after its start the window was there
    scroll.py numbers FILE                      what the times in a file mean: how long between two pictures, and how many of 60 were missed"""
import sys
import time

if sys.argv[1] == "numbers":
    with open(sys.argv[2], encoding="ascii") as file:
        t = [int(x) for x in file][30:]
    gaps = sorted((b - a) / 1000 for a, b in zip(t, t[1:])) or [0]
    missed = sum(max(0, round(g / (1000 / 60)) - 1) for g in gaps)
    at = lambda q: gaps[min(len(gaps) - 1, int(q * len(gaps)))]
    print(f"{len(gaps)} pictures, middle {at(.5):5.1f} ms, 95 of 100 within {at(.95):5.1f}, 99 within {at(.99):6.1f}, longest {gaps[-1]:6.1f} ms; missed {100 * missed / (missed + len(gaps)):5.1f} %")
    raise SystemExit

import gi                                                       # noqa: E402

gi.require_version("Gtk", "4.0")
from gi.repository import Gio, GLib, Gtk, Pango                 # noqa: E402

opens = sys.argv[1] == "open"
seconds, path, work = (0.0, "", 0.0) if opens else (float(sys.argv[1]), sys.argv[2], float((sys.argv + ["0"])[3]))
shown, waiting, begin = [], [], [0]


def busy(rounds):
    x = 1
    for _ in range(rounds):
        x = x * 1103515245 + 12345 & 0xFFFFFFFF
    return x


busy(200000)                                                    # warm
start_of = time.thread_time()
busy(200000)
ROUNDS = int(200000 * work / 1000 / (time.thread_time() - start_of))    # the same work for each picture, whatever else runs


def tick(widget, clock, bar):
    now = clock.get_frame_time()
    begin[0] = begin[0] or now
    busy(ROUNDS)
    bar.set_value((now - begin[0]) / 1e6 * 900 % max(1, bar.get_upper() - bar.get_page_size()))
    waiting.append(clock.get_current_timings())
    while waiting and waiting[0].get_complete():
        if at := waiting.pop(0).get_presentation_time():
            shown.append(at)
            if opens:
                with open("/proc/self/stat", encoding="ascii") as file:
                    born = int(file.read().rsplit(")", 1)[1].split()[19]) / 100
                print(f"{at / 1e3 - born * 1e3:.0f}", flush=True)
                app.quit()
                return GLib.SOURCE_REMOVE
    if not opens and now - begin[0] > seconds * 1e6:
        with open(path, "w", encoding="ascii") as file:
            file.writelines(f"{t}\n" for t in shown)
        app.quit()
        return GLib.SOURCE_REMOVE
    return GLib.SOURCE_CONTINUE


def setup(_, item):
    row = Gtk.Box(spacing=12, margin_top=6, margin_bottom=6, margin_start=16)
    row.append(Gtk.Image(icon_name="folder", pixel_size=32))
    row.append(Gtk.Label(ellipsize=Pango.EllipsizeMode.END, xalign=0))
    item.set_child(row)


def bind(_, item):
    item.get_child().get_last_child().set_text(item.get_item().get_string())


def start(_):
    window = Gtk.ApplicationWindow(application=app, default_width=1200, default_height=800)
    rows = Gtk.StringList.new([f"Row {i} with enough words in it that drawing them is some work, as in any list of files" for i in range(5000)])
    factory = Gtk.SignalListItemFactory()
    factory.connect("setup", setup)
    factory.connect("bind", bind)
    scrolled = Gtk.ScrolledWindow(child=Gtk.ListView(model=Gtk.NoSelection(model=rows), factory=factory))
    window.set_child(scrolled)
    window.present()
    window.add_tick_callback(tick, scrolled.get_vadjustment())


app = Gtk.Application(flags=Gio.ApplicationFlags.NON_UNIQUE)
app.connect("activate", start)
app.run([])
