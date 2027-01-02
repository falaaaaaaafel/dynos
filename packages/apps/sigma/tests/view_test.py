#!/usr/bin/env python3
# The calculator's keys, one after the other, against what has to be in the line. Needs PySide6.
import os, pathlib, sys, tempfile
os.environ.setdefault("QT_QPA_PLATFORM", "offscreen"); os.environ.pop("QT_QPA_GENERIC_PLUGINS", None)
from PySide6.QtCore import QUrl
from PySide6.QtGui import QGuiApplication
from PySide6.QtQml import QQmlComponent, QQmlEngine
here = pathlib.Path(__file__).resolve().parent
stage = tempfile.TemporaryDirectory()        # the app's QML takes the shell's from two folders above
apps = pathlib.Path(stage.name) / "apps"; apps.mkdir()
(apps / "sigma").symlink_to(here / "../qml")
(apps.parent / "shell").symlink_to(here / "../../../../profile/airootfs/usr/share/dynos/shell")
(apps / "Keys.qml").write_text('import QtQuick\nimport "../shell/look"\nimport "sigma"\nSigmaView { width: 500; height: 460; look: Look {}\nfunction sum(keys) { clear(); for (const k of keys.split(" ")) press(k); return line } }\n', encoding="utf-8")
app = QGuiApplication([]); engine = QQmlEngine(); part = QQmlComponent(engine, QUrl.fromLocalFile(str(apps / "Keys.qml"))); view = part.create()
assert view, part.errorString()
checks = [("1 2 × 3 =", "36"), ("1 ÷ 3 =", "0.333333333333"), ("1 ÷ 3 = × 3 =", "1"), ("2 ÷ 3 = ± × 3 =", "-2"), ("2 √ 2 = x² =", "8"), ("2 ^ 6 0 = − 2 ^ 6 0 =", "0"),
          ("2 − 7 = x² =", "25"), ("2 − 7 = + 1 =", "-4"), ("2 − 7 = ±", "5"), ("2 − 7 = ± + 1 =", "6"), ("5 = ±", "−5"), ("5 = 7", "7"), ("2 0 0 = + 1 0 % =", "220"), ("2 = . 5 =", "0.5"), ("8 = 1/x =", "0.125"),
          ("5 ± =", "-5"), ("1 ÷ 3 = AC 3 × 3 =", "9"), ("1 ÷ 3 = ⌫ 4 =", "4"),
          ("7 m+ AC 2 m+ AC 1 m− AC mr =", "8"), ("mc mr =", "0"), ("2 EE 3 =", "2000"), ("2 7 ʸ√x 3 =", "3"), ("sinh⁻¹", "asinh("), ("1 0 0 log₁₀", "100log("), ("log₁₀ 1 0 0 =", "2"), ("log₂ 8 =", "3")]
failed = 0
for keys, want in checks:
    seen = view.sum(keys)
    if seen != want: failed += 1; print(f"FAILED {keys!r}: {seen!r} instead of {want!r}")
print(f"{len(checks)} sums on the keys"); print("Some tests failed." if failed else "All passed."); sys.stdout.flush()
os._exit(failed > 0)
