"""Every style that dynOS gives to apps of GTK is read by GTK without a complaint; needs no screen.
usage: gtk_css_test.py [folder with the styles, as in profile/airootfs/usr/share]"""
import os, pathlib, subprocess, sys
SHARE = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parents[2] / "profile/airootfs/usr/share").resolve()
GTK = SHARE / "dynos/gtk"; version = sys.argv[2] if len(sys.argv) > 2 else None
if not version:     # one process knows one GTK, and neither has to know of a screen
    blind = {k: v for k, v in os.environ.items() if k not in ("DISPLAY", "WAYLAND_DISPLAY")} | {"GTK_A11Y": "none", "NO_AT_BRIDGE": "1"}
    done = [subprocess.run([sys.executable, "-B", __file__, SHARE, v], env=blind, stderr=subprocess.PIPE, text=True) for v in ("3", "4")]
    print(*[line for run in done for line in run.stderr.splitlines() if line and "Gtk-CRITICAL" not in line], sep="\n", file=sys.stderr)   # those miss the screen
    sys.exit(max(run.returncode != 0 for run in done))
try:
    import gi
    gi.require_version("Gtk", f"{version}.0")
    from gi.repository import Gtk
except (ImportError, ValueError) as error:
    print(f"NOT TESTED: GTK {version} is not here ({error})"); sys.exit(0)

failed = 0
themes = [SHARE / f"themes/{name}/gtk-{version}.0/gtk.css" for name in ("dynOS", "dynOS-dark")]
for file in themes if version == "3" else [GTK / "4.css", GTK / "glass.css", *sorted((GTK / "glass").glob("*.css")), *themes]:
    said, css = [], Gtk.CssProvider()
    def complain(_, where, error): said.append(f"{where.get_file().get_basename() if where.get_file() else ''} line {(where.get_start_line() if version == '3' else where.get_start_location().lines) + 1}: {error.message}")
    css.connect("parsing-error", complain)
    try:
        if file.parent.parent.name.startswith("dynOS"): css.load_from_path(str(file))
        # The files in glass/ begin with the one they all share, at the place where it is installed; here it is read from the tree.
        else: css.load_from_data(text if (text := file.read_text().replace("file:///usr/share/dynos/", (SHARE / "dynos").as_uri() + "/")) and version == "4" else text.encode(), *([-1] if version == "4" else []))
    except gi.repository.GLib.Error as error: said = said or [error.message]
    failed += bool(said); print("FAILED" if said else "OK    ", f"GTK {version}", file.relative_to(SHARE), *said, sep="  ")
sys.exit(bool(failed))
