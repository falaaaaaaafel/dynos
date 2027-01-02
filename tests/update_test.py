#!/usr/bin/env python3
"""Updates a made-up dynOS in a folder: folders are the subvolumes, small scripts are btrfs, mount and pacman.
usage: update_test.py     The real disk and the real pacman are tried in the virtual machine (tests/qemu/installed.sh)."""
import importlib.machinery, importlib.util, json, os, shutil, sys, tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parents[1] / "profile/airootfs/usr/local/lib/dynos/update"; failed = 0
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, "" if good else seen)

sys.dont_write_bytecode = True
box = Path(tempfile.mkdtemp(prefix="dynos-update-")); disk, tools, running = box / "disk", box / "tools", box / "running"
loader = importlib.machinery.SourceFileLoader("update", str(HERE)); u = importlib.util.module_from_spec(importlib.util.spec_from_loader("update", loader)); loader.exec_module(u)
u.RUN, u.DISK, u.MINE = box / "run", disk, box / "mine.json"
tools.mkdir()
def tool(name, text): (tools / name).write_text("#!/bin/bash\n" + text); (tools / name).chmod(0o755)
tool("findmnt", f'n=$(basename "$(readlink "{running}")"); echo "{{\\"filesystems\\":[{{\\"source\\":\\"/dev/x[/$n]\\",\\"fstype\\":\\"btrfs\\",\\"options\\":\\"rw,subvol=/$n\\",\\"uuid\\":\\"abcd-1234\\"}}]}}"')
tool("btrfs", 'case $2 in snapshot) cp -R "$3" "$4";; delete) rm -rf "$3";; esac')
for name in ("mount", "umount", "sync", "dkms", "flatpak", "paccache", "pgrep", "nmcli"): tool(name, "exit 0")
tool("pgrep", "exit 1")
tool("mv", '[[ $1 == --exchange ]] && exit 1; exec /bin/mv "$@"')
tool("ldd", 'cat "$1.needs" 2>/dev/null; exit 0')
tool("lsinitcpio", 'cat "$1"')
tool("checkupdates", '[[ -e "$TEST/offline" ]] && { echo "==> ERROR: Cannot fetch updates" >&2; exit 1; }; [[ -s "$TEST/news" ]] || exit 2; cat "$TEST/news"')
# pacman: news has the lines of checkupdates; each part is a file with its version; `breaks` is a script run after installing.
tool("pacman", r'''s=$TEST/running
case "$*" in
  *--print-format\ %s*) while read -r _; do echo 1000000; done < "$TEST/news";;
  *--print-format\ %n*) [[ -e $TEST/stuck ]] && { echo "error: failed to prepare transaction (could not satisfy dependencies)" >&2; exit 1; }; cut -d' ' -f1 "$TEST/news";;
  -Sy\ *) [[ -e $TEST/offline ]] && { echo "error: failed to synchronize all databases (failed to retrieve some files)"; exit 1; }; echo new > "$s/var/lib/pacman/sync/core.db";;
  -S\ --needed*) ;;
  -Suw*) while read -r n _; do echo " $n-1 downloading..."; done < "$TEST/news"; [[ ! -e $TEST/cut ]] || { echo "error: failed retrieving file 'x' from geo.mirror.pkgbuild.com : Could not resolve host"; exit 1; };;
  -Su*) while read -r n _ _ v; do echo "upgrading $n..."; echo "${v%-*}" > "$s/parts/$n"; done < "$TEST/news"; [[ ! -e $TEST/breaks ]] || . "$TEST/breaks";;
esac''')
os.environ.update(PATH=f"{tools}:{os.environ['PATH']}", TEST=str(box), XDG_CACHE_HOME=str(box / "cache"))

def put(path, text="", mode=0o644): path.parent.mkdir(parents=True, exist_ok=True); path.write_text(text); path.chmod(mode)
def fresh():
    """A new, healthy dynOS."""
    global root
    for p in (disk, box / "run", box / "cache"): shutil.rmtree(p, ignore_errors=True)
    for n in ("offline", "cut", "stuck", "breaks", "mine.json"): (box / n).unlink(missing_ok=True)
    s = disk / "@"
    for path in u.PROGRAMS: put(s / path, "#!/bin/sh\nexit 0\n", 0o755)
    put(s / "usr/lib/modules/7.1.0/pkgbase", "linux\n"); put(s / "usr/lib/modules/7.1.0/vmlinuz", "kernel"); put(s / "boot/vmlinuz-linux", "kernel")
    put(s / "boot/initramfs-linux.img", "usr/lib/modules/7.1.0/kernel\n"); put(s / "boot/grub/grub.cfg"); put(s / "etc/default/grub", 'GRUB_TIMEOUT=1\nGRUB_CMDLINE_LINUX_DEFAULT="quiet intel_iommu=on"\n')
    put(s / "etc/os-release", 'NAME="dynOS"\nVERSION="1.0 (Newton)"\n'); put(s / "var/lib/pacman/sync/core.db", "old\n"); (s / "var/log").mkdir()
    put(s / "etc/passwd", "root:x:0:0::/root:/bin/sh\nme:x:1000:1000::/home/me:/bin/sh\nold:x:1001:1001::/:/bin/sh\n"); put(s / "etc/shadow", "root:!:1::::::\nme:first:1::::::\n")
    put(s / "etc/NetworkManager/system-connections/home", "wifi"); put(s / "parts/firefox", "1\n"); put(s / "parts/mesa", "1\n")
    put(box / "news", "firefox 1-1 -> 2-1\nmesa 1:26.1.0-1 -> 1:26.2.0-1\nzlib 1.3-1 -> 1.4-1\n")
    start("@")
def start(name):
    """A restart: another boot, from this subvolume."""
    running.unlink(missing_ok=True); running.symlink_to(disk / name); u.ROOT = Path(running); shutil.rmtree(box / "run", ignore_errors=True)
    start.count = getattr(start, "count", 0) + 1; u.boot = lambda n=start.count: f"boot-{n}"
def work(what):
    """What the service does. Returns the problem, if there is one."""
    held, sys.stdout, sys.stderr = (sys.stdout, sys.stderr), open(os.devnull, "w"), open(os.devnull, "w")
    try: return u.status()["problem"] if u.main(["work", what]) else ""
    except Exception as e: return repr(e)
    finally: sys.stdout, sys.stderr = held
version = lambda name="@": (disk / name / "parts/firefox").read_text().strip()
names = lambda: sorted(p.name.split("-")[0] for p in disk.iterdir())
u.shutil.disk_usage = lambda _: type("free", (), {"free": 10 ** 11})()
real_time = u.datetime
class Clock(real_time):
    ticks = 0
    @classmethod
    def now(cls): cls.ticks += 1; return real_time(2026, 12, 30, 14, cls.ticks // 60, cls.ticks % 60)
u.datetime = Clock

# ---- looking for updates
fresh(); u.check(False); s = u.status()
ok("three updates are found, without a password", s["count"] == 3 and s["size"] == 3_000_000 and not s["problem"], s)
ok("the known ones have their names", s["notes"] == ["Firefox 2 (now 1)", "Graphics 26.2.0 (now 26.1.0)", "And 1 smaller part"], s["notes"])
(box / "offline").touch(); u.check(False); s = u.status()
ok("without internet it says so and still knows the last answer", "no connection" in s["problem"] and s["count"] == 3, s)

# ---- an update that works
fresh(); u.check(False); wrong = work("install"); s = u.status()
ok("an update is installed", wrong == "" and version() == "2" and s["restart"] and s["last"] == "installed" and s["count"] == 0, (wrong, s))
ok("the copy has the system of before", names() == ["@", "@before"] and version(u.copies()[0]) == "1", names())
menu = (disk / "@/boot/grub/custom.cfg").read_text(); copy = u.copies()[0]
ok("the boot menu can start the copy", all(t in menu for t in (f"/{copy}/boot/vmlinuz-linux", f"rootflags=subvol={copy}", "root=UUID=abcd-1234", "quiet intel_iommu=on", "as it was on 30 December 2026")), menu)
start("@"); s = u.status()
ok("after the restart nothing is left to do", not s["restart"] and s["count"] == 0 and len(s["copies"]) == 1 and not s["problem"], s)

# ---- taking it back
put(disk / "@/etc/NetworkManager/system-connections/cafe", "wifi"); put(disk / "@/etc/shadow", "root:!:1::::::\nme:second:1::::::\n")
wrong = work("back-1"); s = u.status()
ok("going back brings the old system for the next start", wrong == "" and version() == "1" and s["restart"] and s["last"] == "back" and not s["problem"], (wrong, s))
ok("the one that runs is still there", version("" + os.readlink(running).split("/")[-1]) == "1" and names() == ["@", "@before", "@undone"], names())
ok("a new Wi-Fi network and a new password stay", (disk / "@/etc/NetworkManager/system-connections/cafe").exists() and "me:second:" in (disk / "@/etc/shadow").read_text() and "root:!:" in (disk / "@/etc/shadow").read_text())
running.unlink(); running.symlink_to(next(disk.glob("@undone-*")))       # what mounted @ still has the same files under its new name
ok("nothing else is installed before the restart", "Restart first" in work("install") and "Restart first" in u.status()["problem"])
start("@"); work("clean")
ok("after the restart the replaced one is gone", names() == ["@", "@before"], names())
work("install"); start("@"); work("install"); start("@"); put(box / "news", "firefox 2-1 -> 3-1\n"); work("install")
ok("two copies stay, not more", names() == ["@", "@before", "@before"] and version() == "3", names())

# ---- what runs keeps its modules until the restart
fresh(); old = os.uname().release
for version_, text in ((old, "old kernel"), ("7.1.0", "kernel")): put(disk / f"@/usr/lib/modules/{version_}/pkgbase", "linux\n"); put(disk / f"@/usr/lib/modules/{version_}/vmlinuz", text)
ok("the modules of the kernel that runs are no reason to go back", "the kernel" not in u.broken(), u.broken())
shutil.rmtree(disk / "@/usr/lib/modules/7.1.0")
ok("  but it has to be right where it is the only one", "the kernel" in u.broken())
ok("a copy that was made by hand has its own time", u.day("@before-20270102-1918").endswith("19:18") and u.day("@before-20270102-191805").endswith("19:18"))

# ---- updates that go wrong
for what, breaks, word in (("a library is missing", 'echo "libfoo.so.3 => not found" > "$s/usr/bin/Hyprland.needs"', "the desktop"), ("an app no longer starts", 'printf "#!/bin/sh\\nexit 3\\n" > "$s/usr/bin/dynos-vault"', "Vault"),
        ("the kernel has no first file system", 'mv "$s/usr/lib/modules/7.1.0" "$s/usr/lib/modules/7.2.0"', "the kernel"), ("pacman stops", 'echo "error: failed to commit transaction (conflicting files)"; exit 1', "conflicting files")):
    fresh(); put(box / "breaks", breaks + "\n"); wrong = work("install"); s = u.status()
    ok(f"{what}: the old system comes back", version() == "1" and s["restart"] and s["last"] == "back" and word in s["problem"] and not (disk / "@/usr/bin/Hyprland.needs").exists(), (wrong, version(), s))
    start("@"); s = u.status(); ok("  and says why after the restart", word in s["problem"] and not s["restart"], s)
fresh(); put(disk / "@/usr/bin/weston.needs", "libold.so => not found\n"); work("install")
ok("what was broken before is no reason to go back", version() == "2" and u.status()["last"] == "installed", u.status())
fresh(); (box / "cut").touch(); wrong = work("install"); s = u.status()
ok("the internet goes away: nothing was changed", "Nothing was changed. There is no connection" in s["problem"] and version() == "1" and names() == ["@"] and not s["restart"] and (disk / "@/var/lib/pacman/sync/core.db").read_text() == "old\n", (wrong, names(), s))
(box / "cut").unlink(); u.check(False); s = u.status(); ok("  and that is over when looking works again", not s["problem"] and s["count"] == 3, s)
fresh(); put(box / "news"); work("install"); ok("nothing new: no copy is kept", names() == ["@"] and u.status()["last"] == "nothing")
fresh(); put(disk / "@/var/lib/pacman/db.lck"); work("install"); ok("a lock that was left over is no obstacle", version() == "2")
fresh(); u.shutil.disk_usage = lambda _: type("free", (), {"free": 10 ** 9})(); ok("too little room is said before anything happens", "too little room" in work("install") and names() == ["@"]); u.shutil.disk_usage = lambda _: type("free", (), {"free": 10 ** 11})()

fresh(); (box / "stuck").touch(); wrong = work("install"); s = u.status()
ok("pacman cannot work out what to do: that is not up to date", "could not satisfy dependencies" in wrong and s["last"] != "nothing" and version() == "1" and names() == ["@"], (wrong, s))
fresh(); put(box / "breaks", 'cp "$s/boot/grub/custom.cfg" "$TEST/menu-then"\n'); work("install"); then = (box / "menu-then").read_text() if (box / "menu-then").exists() else ""
ok("the boot menu has the copy before anything is installed", f"rootflags=subvol={u.copies()[0]}" in then, then)
fresh(); put(box / "breaks", 'rm "$s/usr/lib/modules/7.1.0/vmlinuz"\n'); wrong = work("install"); s = u.status()
ok("the look at the new system fails: the old system comes back", version() == "1" and s["last"] == "back" and s["restart"] and "The update stopped" in s["problem"], (wrong, version(), s))
fresh(); work("install"); start("@"); work("install"); start("@"); lost = u.copies()[-1]; shutil.copytree(disk / "@", disk / f"@before-{Clock.now():%Y%m%d-%H%M%S}"); work("clean")     # the power went away in the third
menu = (disk / "@/boot/grub/custom.cfg").read_text(); ok("the boot menu has no copy that is gone, and each that is there", lost not in u.copies() and lost not in menu and all(n in menu for n in u.copies()), (u.copies(), menu))

# ---- from the boot menu
fresh(); work("install"); copy = u.copies()[0]; start(copy); work("clean"); s = u.status()
ok("a copy knows that it is one", "This is the copy of" in s["problem"] and len(s["copies"]) == 1, s)
ok("and is not updated", "Go back to it" in work("install") and names() == ["@", "@before"] and version(copy) == "1", names())
work("back-1"); start("@"); work("clean"); ok("but can be kept", version() == "1" and names() == ["@", "@before"], names())

fresh(); before = (box / "run").exists(); u.tell(40, "Installing"); s = u.status(); ok("how far it is can be asked", s["busy"] and s["percent"] == 40 and s["message"] == "Installing", s)
shutil.rmtree(box); sys.exit(bool(failed))
