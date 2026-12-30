#!/usr/bin/env python3
"""Packs keys.js as an extension for Chromium and the browsers built on it, and lays down the file with which they take it from this
disk without asking (developer.chrome.com, "external extensions"). Needs openssl. The key is made for each build and not kept: it only
gives the extension its name.   usage: make-extension.py AIRROOTFS"""
import hashlib
import io
import json
import struct
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

root = Path(sys.argv[1])
keys = root / "usr/share/dynos/keys"
VERSION = "1.0"
BROWSERS = ("usr/share/chromium", "usr/share/google-chrome", "opt/google/chrome", "usr/share/brave", "usr/share/brave-browser", "opt/brave.com/brave",
            "usr/share/microsoft-edge", "opt/microsoft/msedge", "usr/share/vivaldi", "opt/vivaldi")
about = {"manifest_version": 3, "name": "Keys of dynOS", "version": VERSION, "description": "Pages name keys as a Mac does: ⌘ for Ctrl.",
         "content_scripts": [{"matches": ["<all_urls>"], "js": ["keys.js", "start.js"], "run_at": "document_start", "all_frames": True, "match_origin_as_fallback": True}]}
taken = json.dumps(json.loads((keys / "taken.json").read_text(encoding="utf-8")), ensure_ascii=False)

packed = io.BytesIO()
with zipfile.ZipFile(packed, "w", zipfile.ZIP_DEFLATED) as archive:
    for name, text in (("manifest.json", json.dumps(about, ensure_ascii=False)), ("keys.js", (keys / "keys.js").read_text(encoding="utf-8")), ("start.js", f"dynosKeys(document, {taken})")):
        archive.writestr(zipfile.ZipInfo(name), text)


def field(number, data):
    """A field of bytes, as protobuf writes it."""
    def small(n):
        return bytes([n]) if n < 128 else bytes([n & 127 | 128]) + small(n >> 7)
    return small(number << 3 | 2) + small(len(data)) + data


with tempfile.TemporaryDirectory() as folder:
    key = Path(folder) / "key"
    subprocess.run(["openssl", "genpkey", "-algorithm", "RSA", "-pkeyopt", "rsa_keygen_bits:2048", "-out", key], check=True, capture_output=True)
    public = subprocess.run(["openssl", "pkey", "-in", key, "-pubout", "-outform", "DER"], check=True, capture_output=True).stdout
    name = hashlib.sha256(public).digest()[:16]
    said = field(1, name)
    signature = subprocess.run(["openssl", "dgst", "-sha256", "-sign", key], check=True, capture_output=True, input=b"CRX3 SignedData\0" + struct.pack("<I", len(said)) + said + packed.getvalue()).stdout
head = field(2, field(1, public) + field(2, signature)) + field(10000, said)
(keys / "keys.crx").write_bytes(b"Cr24" + struct.pack("<II", 3, len(head)) + head + packed.getvalue())
letters = "".join(chr(97 + n) for byte in name for n in (byte >> 4, byte & 15))
for browser in BROWSERS:
    place = root / browser / "extensions"
    place.mkdir(parents=True, exist_ok=True)
    (place / f"{letters}.json").write_text(json.dumps({"external_crx": "/usr/share/dynos/keys/keys.crx", "external_version": VERSION}) + "\n")
