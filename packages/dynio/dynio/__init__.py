"""Dynio, the voice assistant of dynOS."""
import os

VERSION = "1.0"


def socket_path():
    """Here, because the key press must not wait for the rest of the program to load."""
    return os.path.join(os.environ.get("XDG_RUNTIME_DIR") or f"/run/user/{os.getuid()}", "dynio.sock")
