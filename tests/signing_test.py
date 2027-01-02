#!/usr/bin/env python3
"""Signed updates from beginning to end, with the real gpg, repo-add and pacman, in folders of this test: keys that are thrown away
(tools/signing-key.sh), releases that are folders (tools/sign-updates.sh), and a made-up computer that takes its updates from them.
Nothing is asked of GitHub, and no key and no list of this computer is used. Nothing is done as root: `unshare -r` is in the place of sudo,
and what it leaves in root's folder is closed to this test (rights 000), as it would be to the user."""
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
# In the place of sudo: root of a user namespace, which may open what has no rights. It writes down what it was asked for.
lock = box / "root"
(tools / "as-root").write_text(f'''#!/bin/bash
echo "$*" >> {box}/root.log; grep NoNewPrivs /proc/self/status >> {box}/rights.log
[[ ! -e {box}/no-password || $1 != -v ]] || exit 1
[[ $1 != -n ]] || shift
[[ $1 != -[vk] ]] || exit 0
unshare -r "$@"; code=$?
chmod 000 {lock}/* 2>/dev/null
exit $code''')
for one in tools.iterdir():
    one.chmod(0o755)
env = {**os.environ, "PATH": f"{tools}:{os.environ['PATH']}", "DYNOS_KEYS": str(keys), "DYNOS_ROOT_KEYS": str(lock), "DYNOS_SUDO": str(tools / "as-root"), "DYNOS_RELEASES": f"file://{releases}", "XDG_CACHE_HOME": str(box / "cache"), "LC_ALL": "C"}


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
        (self.at / "gnupg/dirmngr.conf").write_text("keyserver hkp://127.0.0.1:9\n")       # pacman looks for a key it does not know: not on the internet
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
run("gpg", "--homedir", thief, "--batch", "--yes", "--quick-generate-key", "dynOS packages", "ed25519", "sign", "never")       # without --batch it wants a terminal
shutil.copy(box / "other.db.tar.gz", signed / "dynos.db"); shutil.copy(box / "tools" / bad.name, bad)
theirs = run("gpg", "--homedir", thief, "--batch", "--yes", "--output", signed / "dynos.db.sig", "--detach-sign", signed / "dynos.db")
said = fresh.update(); check("... and when another key of the same name has signed the list", theirs.returncode == 0 and said != "" and fresh.has("hyprland") == "2", said)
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
check("with the stick nothing ever asked for root", not (box / "root.log").exists())

# ---- the other way: the keys are root's, on this computer ----
for left in (releases, ring, keys, box / "cache"): shutil.rmtree(left)
(releases / "updates").mkdir(parents=True)
make, asked = ["bash", tree / "tools/signing-key.sh"], lambda: (box / "root.log").read_text().splitlines()
(box / "no-password").touch()
done = run(*make, "make", "here")
check("here: without the password nothing is made", "nothing was changed" in done.stderr and asked() == ["-v"] and not lock.exists() and not (ring / "dynos-trusted").exists(), done.stderr)
(box / "no-password").unlink()
done = run(*make, "make", "here")
trusted = [line.split(":")[0] for line in (ring / "dynos-trusted").read_text().split()] if (ring / "dynos-trusted").exists() else []
check("here: two keys are made", done.returncode == 0 and len(trusted) == 2 and all(len(key) == 40 for key in trusted), done.stderr[-800:])
first, reserve = trusted
check("... and the last line says that both are lost with the laptop, and how to copy them", "both are gone" in done.stdout.splitlines()[-1] and f"sudo tar -C {box} -cf STICK/dynos-keys.tar root" in done.stdout.splitlines()[-1], done.stdout)
asroot = lambda *words: run("unshare", "-r", *words)
secrets = lambda: [line.split(":")[9] for line in asroot("/usr/bin/gpg", "--homedir", lock, "--batch", "--with-colons", "--list-secret-keys").stdout.splitlines() if line.startswith("fpr:")]
inside = lambda at: [line.split(":")[9] for line in asroot("/usr/bin/gpg", "--homedir", lock, "--batch", "--with-colons", "--show-keys", lock / at).stdout.splitlines() if line.startswith("fpr:")]
owner = asroot("stat", "-c", "%u %g %a", lock).stdout.strip()
check("the folder is root's, and nobody else can look into it", owner == "0 0 700", owner)
modes = asroot("find", lock / "private-keys-v1.d", lock / "reserve.asc", lock / "openpgp-revocs.d", "-type", "f", "-perm", "/077").stdout
check("... and what is secret in it is closed once more", modes == "", modes)
check("the ring that signs has the first key only, the second has a file of its own", secrets() == [first] and inside("reserve.asc") == [reserve], (secrets(), inside("reserve.asc")))
check("both papers are there", asroot("ls", lock / "openpgp-revocs.d").stdout.split() == sorted(f"{key}.rev" for key in trusted))
check("nothing of it lies with the user, and what goes to everybody has no secret half", not keys.exists() and run("/usr/bin/gpg", "--homedir", box, "--batch", "--with-colons", "--show-keys", ring / "dynos.gpg").stdout.count("pub:") == 2 and b"PRIVATE" not in (ring / "dynos.gpg").read_bytes() and "sec:" not in run("/usr/bin/gpg", "--homedir", box, "--batch", "--with-colons", "--show-keys", ring / "dynos.gpg").stdout)
was = (ring / "dynos-trusted").read_text()
again_ = [run(*make, "make", "here"), run(*make, "make", stick)]
shutil.move(ring, box / "ring"); again_ += [run(*make, "make", "here"), run(*make, "make", stick)]; shutil.rmtree(ring, ignore_errors=True); shutil.move(box / "ring", ring)
check("a second make is refused, also in another copy of the repository", all(done.returncode and "keys already" in done.stderr for done in again_) and secrets() == [first] and (ring / "dynos-trusted").read_text() == was, [done.stderr for done in again_])

built(dynos_system="1", hyprland="1", dynio="1")
(box / "root.log").unlink(); done = sign("n")
check("here: it shows what is new and asks, and only then wants the password", "nothing was signed" in done.stderr and all(f"  new   {name}-1-1-any.pkg.tar.zst" in done.stdout for name in ("dynos-system", "hyprland", "dynio")) and "all 3 packages" in done.stdout and not (box / "root.log").exists() and not (releases / "signed").exists(), done.stdout + done.stderr)
(box / "no-password").touch(); done = sign(); (box / "no-password").unlink()
check("... without it nothing is signed", "nothing was signed" in done.stderr and asked() == ["-v"] and not (releases / "signed").exists(), done.stderr)
(box / "root.log").unlink(); done = sign()
check("here: signed", done.returncode == 0 and "Done: 3 packages, 3 of them new." in done.stdout and len(list(signed.glob("*.sig"))) == 5, done.stdout[-500:] + done.stderr[-800:])
gpg = f"/usr/bin/gpg --homedir {lock} --batch "
check("sudo is asked once, and root runs gpg and nothing else: 3 packages, 2 lists", asked()[0] == "-v" and asked()[1] == f"{gpg}--list-secret-keys {first}" and asked()[2:-2] == [f"{gpg}--quiet --local-user {first} --no-armor --detach-sign -o -"] * 5 and asked()[-2:] == [f"-n /usr/bin/gpgconf --homedir {lock} --kill all", "-k"], asked())
check("what stands in the place of sudo cannot become root", set((box / "rights.log").read_text().split()) == {"NoNewPrivs:", "1"})
(box / "root.log").unlink()
check("once more: nothing to do, and no password", "Nothing to do." in sign().stdout and not (box / "root.log").exists())
home = Computer("home", here(new))
home.pacman("-U", releases / "updates/dynos-system-1-1-any.pkg.tar.zst"); home.knows()
said = home.update("hyprland"); check("here: an installed dynOS takes it", said == "" and home.has("hyprland") == "1", said)
built(hyprland="2"); sign(); said = home.update(); check("... and the next one", said == "" and home.has("hyprland") == "2", said)

shutil.rmtree(keep); shutil.copytree(signed, keep)
bad = signed / "hyprland-3-1-any.pkg.tar.zst"
built(hyprland="3"); sign(); shutil.rmtree(keep); shutil.copytree(signed, keep)
with open(bad, "ab") as file: file.write(b"x")
said = home.update(); check("here: a changed package is refused", said != "" and home.has("hyprland") == "2", said)
again()
theirs = run("gpg", "--homedir", thief, "--batch", "--yes", "--output", f"{bad}.sig", "--detach-sign", bad)
said = home.update(); check("... and the signature of somebody else", theirs.returncode == 0 and ("ignature" in said or "missing from keyring" in said) and home.has("hyprland") == "2", said)
again(); check("... and then the real one comes", home.update() == "" and home.has("hyprland") == "3")

shutil.rmtree(box / "cache"); (signed / "dynio-1-1-any.pkg.tar.zst.sig").unlink(); built(hyprland="4"); (box / "root.log").unlink(); done = sign()
check("what was signed before keeps its signature, and one that lost it is in the list", "  new   dynio-1-1-any.pkg.tar.zst\n" in done.stdout and "  new   dynos-system" not in done.stdout and sum("--detach-sign" in line for line in asked()) == 4 and (signed / "dynio-1-1-any.pkg.tar.zst.sig").exists(), done.stdout + done.stderr)

was = (ring / "dynos-trusted").read_text(); (ring / "dynos-trusted").write_text("--output=x:4:\n" * 2); (box / "root.log").unlink()
done = [sign(), run(*make, "renew", "here")]
check("root's gpg gets no words from the files of the user", all("is no key" in one.stderr for one in done) and not (box / "root.log").exists(), [one.stderr for one in done])
(ring / "dynos-trusted").write_text(was)
lock.chmod(0o755); done = [sign(), run(*make, "renew", "here")]; lock.chmod(0o700)
check("a folder that others can look into is not used", all("only root's" in one.stderr for one in done) and not (box / "root.log").exists(), [one.stderr for one in done])
done = run("bash", tree / "tools/sign-updates.sh", DYNOS_SUDO="")
check("another folder is never used with the real sudo", done.returncode != 0 and "DYNOS_SUDO" in done.stderr, done.stderr)

copy = stick / "dynos-keys.tar"
done = asroot("tar", "-C", box, "-cf", copy, "root")
asroot("rm", "-r", lock); gone = not lock.exists() and "not on this computer" in sign().stderr
back = asroot("tar", "-C", box, "-xpf", copy)
built(hyprland="5"); signing = sign()
check("the copy on a stick brings the folder back", done.returncode == 0 and gone and back.returncode == 0 and signing.returncode == 0 and home.update() == "" and home.has("hyprland") == "5", done.stderr + back.stderr + signing.stderr[-400:])

# ---- here: the first key is stolen ----
shutil.rmtree(keep); shutil.copytree(signed, keep)
done = run(*make, "renew", "here")
trusted = [line.split(":")[0] for line in (ring / "dynos-trusted").read_text().split()]
check("renew here: the second key is the first now, and there is a new second one", done.returncode == 0 and trusted[0] == reserve and trusted[1] not in (first, reserve) and (ring / "dynos-revoked").read_text().split() == [first], done.stderr[-800:])
check("... in the ring only the one that signs, the new second one in its file, and both papers", secrets() == [reserve] and inside("reserve.asc") == [trusted[1]] and {f"{key}.rev" for key in trusted} <= set(asroot("ls", lock / "openpgp-revocs.d").stdout.split()), (secrets(), inside("reserve.asc")))
check("... and the folder is still closed", asroot("stat", "-c", "%u %g %a", lock).stdout.strip() == "0 0 700")
built(dynos_system="2", hyprland="6"); done = sign()
said = home.update()
check("a dynOS that only knows the old pair takes what the second has signed", "Done: 3 packages, 3 of them new." in done.stdout and said == "" and home.has("hyprland") == "6" and home.has("dynos-system") == "2", done.stderr[-400:] + said)
home.knows(); again(); said = home.update("dynio")
check("... and from then on nothing that the first has signed", "dynos: " in said and ("disabled" in said or "revoked" in said or "signature" in said), said)
done = run(*make, "renew", "here"); built(hyprland="7"); signing = sign()
check("renew here works a second time", done.returncode == 0 and (ring / "dynos-revoked").read_text().split() == [first, reserve] and secrets() == [trusted[1]] and signing.returncode == 0, done.stderr[-400:] + signing.stderr[-400:])
asroot("/usr/bin/gpgconf", "--homedir", lock, "--kill", "all"); asroot("rm", "-rf", lock)
shutil.rmtree(box); shutil.rmtree(stick)
for agent in (keys, thief): subprocess.run(["gpgconf", "--homedir", agent, "--kill", "all"], capture_output=True)
sys.exit(1 if failed else 0)
