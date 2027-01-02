#!/usr/bin/env python3
"""Signed updates from beginning to end, with the real gpg, repo-add and pacman, in folders of this test: keys that are thrown away
(tools/signing-key.sh), releases that are folders (tools/sign-updates.sh), and a made-up computer that takes its updates from them.
Nothing is asked of GitHub, and no key and no list of this computer is used."""
import hashlib, importlib.machinery, importlib.util, os, pathlib, shutil, subprocess, sys, tempfile
sys.dont_write_bytecode = True
ROOT, failed = pathlib.Path(__file__).resolve().parents[1], 0
needs = [tool for tool in ("gpg", "pacman", "pacman-key", "repo-add", "bsdtar", "unshare", "curl") if not shutil.which(tool)]
if needs or not os.access("/dev/shm", os.W_OK):
    print(f"NOT TESTED: signed updates, there is no {', '.join(needs) or '/dev/shm'} here")
    sys.exit(0)


def check(name, good, detail=""):
    global failed
    failed += not good
    print(("OK    " if good else "FAIL  ") + name + (f": {detail}" if not good else ""), flush=True)


box, stick = pathlib.Path(tempfile.mkdtemp(prefix="dynos-signing-")), pathlib.Path(tempfile.mkdtemp(prefix="dynos-stick-", dir="/dev/shm"))
tree, keys, releases, tools = box / "tree", box / "keys", box / "releases", box / "tools"
ring = tree / "profile/airootfs/usr/share/pacman/keyrings"
for folder in (tree / "tools", releases / "updates", tools):
    folder.mkdir(parents=True)
for name in ("signing-key.sh", "sign-updates.sh"):
    shutil.copy(ROOT / "tools" / name, tree / "tools")
# The password comes from a file instead of from a person, and GitHub is a folder.
(tools / "gpg").write_text(f'#!/bin/bash\nexec /usr/bin/gpg --pinentry-mode loopback --passphrase-file {box}/password "$@"\n')
(tools / "gh").write_text(f'''#!/bin/bash
echo "$*" >> {box}/gh.log
case "$1 $2" in
  "release view") [[ -d {releases}/$3 ]];;
  "release create") mkdir -p {releases}/$3;;
  "release upload") to={releases}/$3; shift 3; for f; do [[ -f $f ]] && cp "$f" "$to/"; done; true;;
esac''')
(box / "password").write_text("of this test\n")
for one in tools.iterdir():
    one.chmod(0o755)
env = {**os.environ, "PATH": f"{tools}:{os.environ['PATH']}", "DYNOS_KEYS": str(keys), "DYNOS_RELEASES": f"file://{releases}", "XDG_CACHE_HOME": str(box / "cache"), "LC_ALL": "C"}


def run(*words, said="", **more):
    return subprocess.run([str(word) for word in words], env={**env, **more}, input=said, capture_output=True, text=True)


def package(name, version, release, text=""):
    """What makepkg would make, as small as it goes."""
    work = pathlib.Path(tempfile.mkdtemp(dir=box))
    (work / "usr/share").mkdir(parents=True)
    (work / "usr/share" / name).write_text(f"{name} {version} {text}\n")
    if name == "dynos-system" and ring.exists():
        shutil.copytree(ring, work / "usr/share/pacman/keyrings")
    (work / ".PKGINFO").write_text(f"pkgname = {name}\npkgbase = {name}\npkgver = {version}-1\npkgdesc = x\nurl = x\nbuilddate = 1\npackager = x\nsize = 10\narch = any\n")
    for old in release.glob(f"{name}-*"):
        old.unlink()
    at = release / f"{name}-{version}-1-any.pkg.tar.zst"
    subprocess.run(["bsdtar", "--zstd", "-cf", at, ".PKGINFO", "usr"], cwd=work, check=True)
    return at


def built(**versions):
    """What publish-updates.yml leaves behind: packages and a list, without a signature."""
    at = releases / "updates"
    for name, version in versions.items():
        package(name.replace("_", "-"), *(version if isinstance(version, tuple) else (version,))[:1], at, *(version[1:] if isinstance(version, tuple) else ()))
    for old in at.glob("dynos.*"):
        old.unlink()
    subprocess.run(["repo-add", "-q", at / "dynos.db.tar.gz", *at.glob("*.zst")], check=True, capture_output=True)
    for x in ("db", "files"):
        (at / f"dynos.{x}").unlink()
        (at / f"dynos.{x}.tar.gz").rename(at / f"dynos.{x}")


def sign(answer="y"):
    return run("bash", tree / "tools/sign-updates.sh", said=answer + "\n")


class Computer:
    """An installed dynOS: a root of its own, a keyring of its own, the real pacman."""

    def __init__(self, name, section):
        self.at = box / name
        for folder in ("etc", "var/lib/pacman", "cache", "hooks", "run"):
            (self.at / folder).mkdir(parents=True)
        run("unshare", "-r", "pacman-key", "--gpgdir", self.at / "gnupg", "--init", PATH=os.environ["PATH"])
        self.section(section)

    def section(self, text):
        self.options = f"[options]\nRootDir = {self.at}\nDBPath = {self.at}/var/lib/pacman\nCacheDir = {self.at}/cache\nLogFile = {self.at}/log\nGPGDir = {self.at}/gnupg\nHookDir = {self.at}/hooks\nArchitecture = auto\nDisableSandbox\nSigLevel = Required DatabaseOptional\nLocalFileSigLevel = Optional\n"
        (self.at / "etc/pacman.conf").write_text(self.options + "\n" + text + "\n")

    def knows(self):
        """What system.install does: pacman-key has the folder of the keyrings built in, so a copy of it looks here."""
        script = self.at / "pacman-key"
        script.write_text(pathlib.Path(shutil.which("pacman-key")).read_text().replace("/usr/share/pacman/keyrings", f"{self.at}/usr/share/pacman/keyrings"))
        return run("unshare", "-r", "bash", script, "--gpgdir", self.at / "gnupg", "--populate", "dynos", PATH=os.environ["PATH"])

    def pacman(self, *words, **more):
        return run("unshare", "-r", "pacman", "--config", self.at / "etc/pacman.conf", "--noconfirm", *words, PATH=os.environ["PATH"], **more)

    def update(self, *names):
        """Returns "" or what was wrong."""
        shutil.rmtree(self.at / "cache"); (self.at / "cache").mkdir()
        done = self.pacman("-Syy")
        if done.returncode == 0:
            done = self.pacman("-Su", *names)
        return "" if done.returncode == 0 else done.stdout[-300:] + done.stderr[-300:]

    def has(self, name):
        try:
            return (self.at / "usr/share" / name).read_text().split()[1]
        except OSError:
            return ""


loader = importlib.machinery.SourceFileLoader("update", str(ROOT / "profile/airootfs/usr/local/lib/dynos/update"))
update = importlib.util.module_from_spec(importlib.util.spec_from_loader("update", loader))
loader.exec_module(update)
old, new = update.UNSIGNED, update.SIGNED
check("the program knows both lists", "/releases/download/updates\n" in old and "/releases/download/signed\n" in new and "Required TrustedOnly" in new)
with open(ROOT / "build/build-iso.sh") as f:
    image = f.read()
check("... and the image names the same two", all(words in image for words in ("SigLevel = Optional TrustAll\\nServer = '$from/updates", "SigLevel = Required TrustedOnly\\nServer = '$from/signed")) and update.FROM in image)
here = lambda text: text.replace(update.FROM, f"file://{releases}")
update.UNSIGNED, update.SIGNED = here(old), here(new)


def changes_over(computer):
    """signed() of the update program on this computer."""
    update.ROOT, update.RUN = computer.at, computer.at / "run"
    update.run = lambda *words, check=True: run("unshare", "-r", *words, "--gpgdir", computer.at / "gnupg", "--disable-sandbox", PATH=os.environ["PATH"])
    update.signed()
    return here(new) in (computer.at / "etc/pacman.conf").read_text()


# ---- before there is a key ----
built(dynos_system="1", hyprland="1", dynio="1")
before = Computer("before", here(old))
check("without a key updates come as they always did", before.update("dynos-system", "hyprland") == "" and before.has("hyprland") == "1" and not changes_over(before), before.has("hyprland"))
check("and nothing can be signed", "no key yet" in sign().stderr)

# ---- the keys ----
done = run("bash", tree / "tools/signing-key.sh", "make", box)
check("the copy does not go to the disk that has the key", "on the same disk" in done.stderr and not (ring / "dynos-trusted").exists(), done.stderr)
done = run("bash", tree / "tools/signing-key.sh", "make", stick)
trusted = (ring / "dynos-trusted").read_text().split() if (ring / "dynos-trusted").exists() else []
check("two keys are made", done.returncode == 0 and len(trusted) == 2 and all(line.endswith(":4:") and len(line) == 43 for line in trusted), done.stderr[-800:])
first, reserve = (line.split(":")[0] for line in trusted)
secret = lambda key: run("gpg", "--homedir", keys, "--batch", "--list-secret-keys", key).returncode == 0
check("only the first stays on this computer", secret(first) and not secret(reserve))
there = run("gpg", "--homedir", keys, "--batch", "--with-colons", "--show-keys", stick / "dynos-keys.asc").stdout
check("the stick has both, and the papers that take them back", there.count("sec:") == 2 and (stick / f"{first}.rev").exists() and (stick / f"{reserve}.rev").exists())
check("what goes to everybody has no secret half", b"PRIVATE" not in (ring / "dynos.gpg").read_bytes() and "sec:" not in run("gpg", "--homedir", keys, "--batch", "--with-colons", "--show-keys", ring / "dynos.gpg").stdout)
check("a second pair is not made over the first", "keys already" in run("bash", tree / "tools/signing-key.sh", "make", stick).stderr)

# ---- signing ----
built(dynos_system="2")
done = sign("n")
check("it shows what is new and asks", "nothing was signed" in done.stderr and "dynos-system-2-1-any.pkg.tar.zst" in done.stdout and not (releases / "signed").exists(), done.stdout + done.stderr)
done = sign()
signed = releases / "signed"
check("signed", done.returncode == 0 and "Done: 3 packages, 3 of them new." in done.stdout and {f.name for f in signed.iterdir()} == {"dynos.db", "dynos.db.sig", "dynos.files", "dynos.files.sig"} | {f"{name}-1-any.pkg.tar.zst{end}" for name in ("dynos-system-2", "hyprland-1", "dynio-1") for end in ("", ".sig")}, done.stdout[-500:] + done.stderr[-800:])
sent = [line.split() for line in (box / "gh.log").read_text().splitlines() if line.startswith("release upload")]
check("the packages go first and the list last", len(sent) == 2 and sent[1][-1] == "dynos.db" and any("hyprland" in word for word in sent[0]), sent)
check("once more: nothing to do", "Nothing to do." in sign().stdout)

# ---- a dynOS from before the key ----
before.section(here(old).replace("/updates", "/signed"))
check("a signed list stops a dynOS that does not know the key: that is why it has an address of its own", before.update() != "")
before.section(here(old))
for left in (before.at / "var/lib/pacman/sync").iterdir(): left.unlink()
check("the old list still works for it, and brings the key", before.update() == "" and before.has("dynos-system") == "2" and (before.at / "usr/share/pacman/keyrings/dynos-trusted").exists())
check("before the key is known it does not change over", not changes_over(before))
done = before.knows()
check("the key is known", done.returncode == 0, done.stdout + done.stderr)
(releases / "signed").rename(releases / "away")
check("without the signed list it does not change over, and updates still come", not changes_over(before) and before.update() == "")
(releases / "away").rename(releases / "signed")
was = (before.at / "etc/pacman.conf").read_text()
check("then it changes over, and nothing else in the file is touched", changes_over(before) and (before.at / "etc/pacman.conf").read_text().strip() == was.replace(here(old), here(new)).strip())
check("the list on the disk is the signed one at once, even if the update then stops", before.pacman("-Sp", "hyprland").returncode == 0 and (before.at / "var/lib/pacman/sync/dynos.db.sig").exists())
built(hyprland="2"); sign()
check("the next update is a signed one", before.update() == "" and before.has("hyprland") == "2", before.has("hyprland"))
mine = Computer("mine", here(old).replace("TrustAll", "TrustedOnly"))
shutil.copytree(ring, mine.at / "usr/share/pacman/keyrings"); mine.knows()
check("lines that a person has changed stay", not changes_over(mine))

# ---- a new one ----
fresh = Computer("fresh", here(new))
fresh.pacman("-U", releases / "updates/dynos-system-2-1-any.pkg.tar.zst"); fresh.knows()   # as it comes from the image
said = fresh.update("hyprland")
check("a new dynOS takes the signed ones from the beginning", said == "" and fresh.has("hyprland") == "2", said)
# Our own hyprland and quickshell have names that Arch has too. Ours come first in pacman.conf: a higher number at Arch changes nothing, and
# no IgnorePkg is needed, which would hold back everything else one day.
with open(ROOT / "profile/pacman.conf") as f:
    lines = [line.strip() for line in f]
check("our list stands before those of Arch, and nothing is held back", lines.index("@REPO_LOCAL@") < lines.index("[core]") < lines.index("[extra]") and not any(line.startswith("IgnorePkg") for line in lines))
arch = box / "arch"; arch.mkdir()
package("hyprland", "9", arch); package("other", "9", arch)
subprocess.run(["repo-add", "-q", arch / "extra.db.tar.gz", *arch.glob("*.zst")], check=True, capture_output=True)
extra = f"\n[extra]\nSigLevel = Optional TrustAll\nServer = file://{arch}\n"
both = Computer("both", here(old) + extra)
shutil.copytree(ring, both.at / "usr/share/pacman/keyrings"); both.knows()
said = both.update("hyprland", "other")
check("of two with one name pacman takes ours, and the rest from Arch", said == "" and (both.has("hyprland"), both.has("other")) == ("2", "9"), (said, both.has("hyprland"), both.has("other")))
check("... also after the change to the signed list", changes_over(both) and both.update() == "" and both.has("hyprland") == "2" and (both.at / "etc/pacman.conf").read_text().index("[dynos]") < (both.at / "etc/pacman.conf").read_text().index("[extra]"), both.has("hyprland"))
shutil.copytree(both.at / "var/lib/pacman/sync", both.at / "run/sync"); both.section(here(old) + extra)       # an update that stops puts the lists of before back
for left in (both.at / "run/sync").glob("dynos.*"): left.unlink()
changes_over(both); shutil.rmtree(both.at / "var/lib/pacman/sync"); shutil.copytree(both.at / "run/sync", both.at / "var/lib/pacman/sync")
done = both.pacman("-Sp", "hyprland")
check("after an update that stopped pacman still works", done.returncode == 0 and "/signed/hyprland" in done.stdout, done.stdout + done.stderr)
cache = box / "user"; cache.mkdir()
for path in [fresh.at / "gnupg", *(fresh.at / "gnupg").rglob("*")]:
    if not path.is_socket(): path.chmod(path.stat().st_mode & ~0o222)
done = run("unshare", "-r", "pacman", "--config", fresh.at / "etc/pacman.conf", "--dbpath", cache, "--logfile", "/dev/null", "-Sy", PATH=os.environ["PATH"])
check("looking for updates needs no right to write into the keyring", done.returncode == 0 and (cache / "sync/dynos.db").exists(), done.stderr)
for path in [fresh.at / "gnupg", *(fresh.at / "gnupg").rglob("*")]:
    if not path.is_socket(): path.chmod(path.stat().st_mode | 0o200)

# ---- somebody who can write into the release ----
keep = box / "keep"; shutil.copytree(signed, keep)


def again():
    shutil.rmtree(signed); shutil.copytree(keep, signed)


built(hyprland="3", dynio="2"); sign(); shutil.rmtree(keep); shutil.copytree(signed, keep)
bad = signed / "hyprland-3-1-any.pkg.tar.zst"
package("hyprland", "3", box / "tools", "not ours"); shutil.copy(box / "tools" / bad.name, bad)
check("another package under the same name is refused", fresh.update() != "" and fresh.has("hyprland") == "2")
again()
subprocess.run(["repo-add", "-q", box / "other.db.tar.gz", box / "tools" / bad.name], check=True, capture_output=True)
shutil.copy(box / "tools" / bad.name, bad); shutil.copy(box / "other.db.tar.gz", signed / "dynos.db")
said = fresh.update(); check("... also with a list that names it", "ignature" in said and fresh.has("hyprland") == "2", said)
(signed / "dynos.db.sig").unlink()
said = fresh.update(); check("... also when the list has no signature at all", said != "" and fresh.has("hyprland") == "2", said)
again(); shutil.copy(box / "tools" / bad.name, bad); pathlib.Path(f"{bad}.sig").unlink()
said = fresh.update(); check("... and a package without one", said != "" and fresh.has("hyprland") == "2", said)
again()
thief = box / "thief"; thief.mkdir(mode=0o700)
run("gpg", "--homedir", thief, "--yes", "--quick-generate-key", "dynOS packages", "ed25519", "sign", "never")
shutil.copy(box / "other.db.tar.gz", signed / "dynos.db"); shutil.copy(box / "tools" / bad.name, bad)
run("gpg", "--homedir", thief, "--yes", "--output", signed / "dynos.db.sig", "--detach-sign", signed / "dynos.db")
said = fresh.update(); check("... and when another key of the same name has signed the list", said != "" and fresh.has("hyprland") == "2", said)
again()
check("and then the real ones come again", fresh.update() == "" and fresh.has("hyprland") == "3")

# ---- built again under the same version ----
digest = lambda at: hashlib.sha256(at.read_bytes()).hexdigest()
was = digest(signed / "hyprland-3-1-any.pkg.tar.zst")
built(hyprland=("3", "built again"), dynio="3"); done = sign()
check("the same version built again stays as it was signed", "1 built again" in done.stdout and digest(signed / "hyprland-3-1-any.pkg.tar.zst") == was and digest(releases / "updates/hyprland-3-1-any.pkg.tar.zst") != was, done.stdout)
check("... and everything fits together", fresh.update("dynio") == "" and fresh.has("dynio") == "3")

# ---- this computer is gone, the stick is there ----
shutil.rmtree(keys); keys.mkdir(mode=0o700)
check("without the key it says so", "not on this computer" in sign().stderr)
run("gpg", "--homedir", keys, "--import", stick / "dynos-keys.asc")
built(hyprland="4"); done = sign()
check("the stick brings it back", done.returncode == 0 and fresh.update() == "" and fresh.has("hyprland") == "4", done.stderr[-500:])

# ---- the first key is stolen ----
shutil.rmtree(keys); keys.mkdir(mode=0o700)
done = run("bash", tree / "tools/signing-key.sh", "renew", stick)
trusted = [line.split(":")[0] for line in (ring / "dynos-trusted").read_text().split()]
check("renew: the second key is the first now, and there is a new second one", done.returncode == 0 and trusted[0] == reserve and trusted[1] not in (first, reserve) and (ring / "dynos-revoked").read_text().split() == [first], done.stderr[-800:])
check("... the stick has both, this computer the one", run("gpg", "--homedir", keys, "--batch", "--with-colons", "--show-keys", stick / "dynos-keys.asc").stdout.count("sec:") == 2 and secret(reserve) and not secret(trusted[1]) and not secret(first))
built(dynos_system="3", hyprland="5"); done = sign()
check("everything is signed anew", done.returncode == 0 and "Done: 3 packages, 3 of them new." in done.stdout, done.stdout[-400:] + done.stderr[-400:])
check("a dynOS that only knows the old pair takes it", fresh.update() == "" and fresh.has("hyprland") == "5" and fresh.has("dynos-system") == "3")
fresh.knows()
again(); said = fresh.update("dynio")
check("... and from then on nothing that the stolen key has signed", "dynos: " in said and ("disabled" in said or "revoked" in said or "signature" in said), said)
print("      " + next((line for line in said.splitlines() if line.startswith("error: dynos")), "")) if "-v" in sys.argv else None
shutil.rmtree(box); shutil.rmtree(stick)
for agent in (keys, thief): subprocess.run(["gpgconf", "--homedir", agent, "--kill", "all"], capture_output=True)
sys.exit(1 if failed else 0)
