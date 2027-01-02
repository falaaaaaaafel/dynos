#!/usr/bin/env python3
"""own-icon: a picture that was copied, itself or as a file, becomes an icon in our folder; anything else becomes none. With stand-ins for
wl-paste and shape-icon.   usage: own_icon_test.py"""
import os, shutil, subprocess, sys, tempfile
from pathlib import Path

LIB = Path(__file__).resolve().parents[1] / "profile/airootfs/usr/local/lib/dynos"; failed = 0
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, "" if good else seen)
def script(path, text): path.write_text("#!/bin/bash\n" + text); path.chmod(0o755)

with tempfile.TemporaryDirectory() as box:
    box = Path(box); lib = box / "lib"; bin_ = box / "bin"; data = box / "data"; [p.mkdir() for p in (lib, bin_, data)]
    shutil.copy(LIB / "own-icon", lib / "own-icon")
    script(lib / "shape-icon", 'grep -q broken "$1" && exit 1\nprintf "shaped " > "$2"; cat "$1" >> "$2"\n')
    script(bin_ / "wl-paste", 'if [ "$1" = --list-types ]; then cat "$CLIP/types"; else cat "$CLIP/${@: -1}" ; fi\n')
    def run(app, types, **clips):
        clip = Path(tempfile.mkdtemp(dir=box)); (clip / "types").write_text("\n".join(types)); (clip / "image").mkdir(); (clip / "text").mkdir()
        for name, text in clips.items(): (clip / name.replace("_", "/", 1).replace("_", "-")).write_bytes(text)
        return subprocess.run([sys.executable, "-B", lib / "own-icon", app], capture_output=True, text=True, env={**os.environ, "PATH": f"{bin_}:{os.environ['PATH']}", "CLIP": str(clip), "XDG_DATA_HOME": str(data)})
    done = run("org.example.App", ["text/plain", "image/png"], image_png=b"dots"); to = Path(done.stdout.strip())
    ok("a copied picture becomes an icon in our folder", done.returncode == 0 and to.parent == data / "dynos/icons" and to.read_bytes() == b"shaped dots", done)
    again = Path(run("org.example.App", ["image/png"], image_png=b"dots").stdout.strip()); ok("each has a name of its own", again != to and again.is_file(), again)
    odd = Path(run("../../etc/x y", ["image/png"], image_png=b"dots").stdout.strip()); ok("whatever the app is called, it stays there", odd.parent == data / "dynos/icons", odd)
    mine = box / "My picture é.png"; mine.write_bytes(b"mine")
    done = run("a", ["text/uri-list"], **{"text_uri_list": (mine.as_uri() + "\r\n").encode()}); ok("a copied file does too, and stays as it was", done.returncode == 0 and Path(done.stdout.strip()).read_bytes() == b"shaped mine" and mine.read_bytes() == b"mine", done)
    (box / "a.txt").write_text("secret"); before = len(list((data / "dynos/icons").iterdir()))
    ok("no other file", run("a", ["text/uri-list"], text_uri_list=(box / "a.txt").as_uri().encode()).returncode == 3)
    ok("nor words", run("a", ["text/plain"]).returncode == 3)
    ok("one that cannot be drawn says so", run("a", ["image/png"], image_png=b"broken").returncode == 4)
    os.remove(bin_ / "wl-paste"); os.symlink("/usr/bin/false", bin_ / "wl-paste"); ok("without wl-paste there is no picture", run("a", ["image/png"]).returncode == 3)
    ok("and nothing is left behind", len(list((data / "dynos/icons").iterdir())) == before)
print("All passed." if not failed else f"{failed} failed."); sys.exit(bool(failed))
