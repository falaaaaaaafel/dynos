#!/usr/bin/env python3
"""A mouse for a sway that has none: apps listen to a pointer only while there is one. It lies still and stays until it is stopped;
`swaymsg seat seat0 cursor` moves it and presses its buttons."""
import subprocess, sys, tempfile
from pathlib import Path
from pywayland.client import Display

place = Path(tempfile.mkdtemp()) / "protocols"; place.mkdir(); (place / "__init__.py").touch()
subprocess.run([sys.executable, "-m", "pywayland.scanner", "-i", "/usr/share/wayland/wayland.xml", "/usr/share/wlr-protocols/unstable/wlr-virtual-pointer-unstable-v1.xml", "-o", str(place)], check=True)
sys.path.insert(0, str(place.parent))
from protocols.wlr_virtual_pointer_unstable_v1 import ZwlrVirtualPointerManagerV1

display, makers = Display(), []; display.connect(); registry = display.get_registry()
def seen(registry, number, name, version):
    if name == "zwlr_virtual_pointer_manager_v1": makers.append(registry.bind(number, ZwlrVirtualPointerManagerV1, 1))
registry.dispatcher["global"] = seen; display.roundtrip()
mouse = makers[0].create_virtual_pointer(None); display.roundtrip(); print("a mouse is there", flush=True)
while display.dispatch(block=True) >= 0: pass
