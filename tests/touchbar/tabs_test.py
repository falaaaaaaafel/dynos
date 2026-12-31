#!/usr/bin/env python3
"""The tabs of a real Firefox on the Touch Bar: Firefox runs without a window, with our dynos.cfg, and this is the bar.

What this proves: Firefox tells the names of its tabs and which one is in front, tells again when that changes, goes to the tab that
the bar asks for and finds the bar again after it was away. Not the real bar, and no finger."""
import json, os, shutil, socket, subprocess, sys, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FIREFOX = Path("/usr/lib/firefox")

if not ((FIREFOX / "dynos.cfg").exists() and Path("/usr/share/dynos").exists() and shutil.which("bwrap")):
    sys.exit("skipped: this needs dynOS with Firefox and bwrap")

work = Path(tempfile.mkdtemp(prefix="bar-tabs-", dir=os.environ.get("DYNOS_TEST_PLACE")))
count = 0


def check(what, name):
    global count
    count += 1
    print("ok " if what else "NO ", name, flush=True)
    if not what:
        raise SystemExit(f"FAIL: {name}")


class Bar:
    def __init__(self):
        path = work / "run/dynos-tabs.sock"
        path.unlink(missing_ok=True)
        self.door = socket.socket(socket.AF_UNIX)
        self.door.bind(str(path))
        self.door.listen(1)
        self.door.settimeout(150)

    def meet(self):
        self.line = self.door.accept()[0]
        self.line.settimeout(60)
        self.words = self.line.makefile("r", encoding="utf-8")
        return self

    def until(self, right, name):
        try:
            while True:
                said = json.loads(self.words.readline())
                if right(said):
                    check(True, name)
                    return said
        except (OSError, ValueError) as error:
            raise SystemExit(f"FAIL: {name}: {error}")

    def go(self, tab):
        self.line.sendall((json.dumps({"tab": tab}) + "\n").encode())

    def close(self):
        self.words.close()
        self.line.close()
        self.door.close()


def page(name):
    file = work / f"{name}.html"
    # The title of one of them changes by itself, as that of a page with messages does: something happens without a finger.
    turn = "<script>let n = 0; setInterval(() => document.title = 'Two — ünï' + (++n % 2 ? '.' : ''), 3000)</script>" if name == "Two" else ""
    file.write_text(f"<meta charset=utf-8><title>{name} — ünï</title>{turn}", encoding="utf-8")
    return file.as_uri()


run = None
try:
    (work / "run").mkdir(mode=0o700)
    (work / "me").mkdir()
    (work / "me/user.js").write_text('user_pref("browser.shell.checkDefaultBrowser", false);user_pref("browser.aboutwelcome.enabled", false);user_pref("datareporting.policy.dataSubmissionEnabled", false);'
        'user_pref("app.normandy.enabled", false);user_pref("browser.startup.homepage_override.mstone", "ignore");user_pref("toolkit.telemetry.enabled", false);user_pref("browser.startup.page", 0);'
        'user_pref("browser.dom.window.dump.enabled", true);user_pref("devtools.console.stdout.chrome", true);')
    env = {"PATH": "/usr/bin", "HOME": str(work), "XDG_RUNTIME_DIR": str(work / "run"), "MOZ_HEADLESS": "1", "LANG": "C.UTF-8", "DBUS_SESSION_BUS_ADDRESS": "disabled:"}
    # The Firefox of this computer with our files in their places; what label-keys copied to /etc would be read first.
    share = ROOT / "profile/airootfs/usr/share/dynos"
    call = ["bwrap", "--die-with-parent", "--ro-bind", "/", "/", "--dev", "/dev", "--proc", "/proc", "--unshare-net", "--bind", str(work), str(work), "--tmpfs", "/etc/firefox",
            "--ro-bind", str(share), "/usr/share/dynos", "--ro-bind", str(ROOT / "profile/airootfs/usr/lib/firefox/dynos.cfg"), "/usr/lib/firefox/dynos.cfg",
            str(FIREFOX / "firefox"), "--no-remote", "--profile", str(work / "me")]
    bar = Bar()
    run = subprocess.Popen(call + [page("One"), page("Two"), page("Three")], env=env, stdout=open(work / "errors", "w"), stderr=subprocess.STDOUT)
    bar.meet()
    names = ["One — ünï", "Two — ünï", "Three — ünï"]
    right = lambda s: [t.rstrip(".") for t in s["tabs"]] == names
    said = bar.until(lambda s: right(s), "the names of all tabs, with every letter")
    check(said["at"] == 0, "the first is in front")
    bar.go(2)
    bar.until(lambda s: s["at"] == 2, "a finger on the third goes there")
    bar.go(7)
    bar.go(1)
    bar.until(lambda s: s["at"] == 1, "one that is not there changes nothing")
    # Another bar in its place, as after an update: the next thing that happens in Firefox finds it.
    bar.go(0)
    bar.until(lambda s: s["at"] == 0, "back at the first")
    old, bar = bar, Bar()
    old.close()
    bar.meet().until(right, "the new bar gets all of it again")
    print(f"the tabs of Firefox: ok, {count} checks")
finally:
    if run:
        run.terminate()
        try:
            run.wait(20)
        except subprocess.TimeoutExpired:
            run.kill()
    if "--keep" not in sys.argv:
        shutil.rmtree(work, ignore_errors=True)
    else:
        print(work)
