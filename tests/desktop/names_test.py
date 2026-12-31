#!/usr/bin/env python3
"""An app takes the parts of the desktop (kit, look, physics) beside its own. Two files with one name hide each other, and the app does not
start. So no file of an app is called like one of the parts."""
import pathlib, sys
root = pathlib.Path(__file__).resolve().parents[2]; shell = root / "profile/airootfs/usr/share/dynos/shell"
parts = {f.stem for d in ("kit", "look", "physics") for f in (shell / d).glob("*.qml")}
twice = [str(f.relative_to(root)) for f in root.glob("packages/apps/*/qml/**/*.qml") if f.stem in parts]
print("FAILED these hide a part of the desktop:" if twice else "All passed.", *twice); sys.exit(bool(twice))
