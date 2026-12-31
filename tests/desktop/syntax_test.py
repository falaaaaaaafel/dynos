"""Every QML file of dynOS can be read: one mistake in one file, and the desktop does not start at all.
usage: syntax_test.py [DYNOSHELL (without our patch)]    Needs qmlformat (PySide6 or qt6-declarative)."""
import importlib.util, re, shutil, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.find_spec("PySide6")
beside = Path(spec.origin).parent / "qmlformat" if spec and spec.origin else Path("/nowhere")
tool = str(beside) if beside.is_file() else shutil.which("qmlformat") or shutil.which("qmlformat", path="/usr/lib/qt6/bin")
if not tool: sys.exit("FAILED qmlformat is missing, so nothing was read")
files = [p for d in (ROOT / "profile", ROOT / "packages", ROOT / "tests") for p in sorted(d.rglob("*.qml"))]
work = tempfile.TemporaryDirectory()
if sys.argv[1:]:                          # of DynoShell, what the patch changes
    shutil.copytree(sys.argv[1], work.name, dirs_exist_ok=True, ignore=shutil.ignore_patterns(".git"))
    for patch in sorted((ROOT / "packages/dynoshell").glob("*.patch")):
        subprocess.run(["patch", "-p1", "-E", "-s", "-i", str(patch)], cwd=work.name, check=True)
        files += [Path(work.name, name) for name in re.findall(r"^\+\+\+ b/(\S+\.qml)", patch.read_text(), re.M) if not name.startswith("tests/")]
    files = [f for f in files if f.exists()]        # a later patch may take a file away

def read(path):
    done = subprocess.run([tool, str(path)], capture_output=True, text=True)
    return "" if done.returncode == 0 else f"{path}: {(done.stderr or done.stdout).strip()[:300]}"

with ThreadPoolExecutor(4) as pool: bad = [text for text in pool.map(read, files) if text]
print(*[f"FAILED {text}" for text in bad], sep="\n", end="\n" if bad else "")
if len(files) < 50: sys.exit(f"FAILED only {len(files)} QML files found")
print(f"{len(files)} QML files read, {len(bad)} with mistakes")
sys.exit(bool(bad))
