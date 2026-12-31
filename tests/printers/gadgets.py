"""Printers that are not there. The kernel's dummy_hcd is a USB port whose other end is this same computer; what is plugged in
is described through configfs. So udev, libusb and CUPS see a device on a cable, with the device ID of a real printer."""
import os
import select
import socket
import struct
import subprocess
import threading
import time
from pathlib import Path

CONFIG = Path("/sys/kernel/config/usb_gadget")
VENDORS = {"EPSON": 0x04B8, "Canon": 0x04A9, "Hewlett-Packard": 0x03F0, "HP": 0x03F0, "Brother": 0x04F9, "Samsung": 0x04E8, "Kyocera": 0x0482, "Zijiang": 0x0416}


def ready():
    for name in ("libcomposite", "usb_f_printer", "usb_f_fs"):
        subprocess.run(["modprobe", name], check=True)
    subprocess.run(["modprobe", "dummy_hcd", "num=2"], check=True)
    for _ in range(50):
        if CONFIG.is_dir():
            return
        time.sleep(0.1)
    raise RuntimeError("no configfs")


class Printer:
    """A printer with a cable. What it is sent is kept in .data. With .ipp it also speaks IPP over USB (an AirPrint printer)."""

    def __init__(self, ident, serial="DYN0001", port=0, ipp=None):
        part = dict(p.split(":", 1) for p in ident.split(";") if ":" in p)
        self.ident, self.serial, self.port, self.ipp = ident, serial, port, ipp
        self.make, self.model = part["MFG"], part["MDL"]
        self.data, self.on, self.folder = b"", False, CONFIG / f"p{port}"

    def plug(self):
        f = self.folder; f.mkdir(); self.data = b""
        (f / "idVendor").write_text(hex(VENDORS.get(self.make, 0x1D6B))); (f / "idProduct").write_text(hex(0x1100 + sum(self.model.encode()) % 0xE00)); (f / "bcdUSB").write_text("0x0200")
        (f / "strings/0x409").mkdir(); (f / "configs/c.1").mkdir()
        for name, text in (("serialnumber", self.serial), ("manufacturer", self.make), ("product", self.model)):
            (f / "strings/0x409" / name).write_text(text)
        (f / f"functions/printer.p{self.port}").mkdir(); (f / f"functions/printer.p{self.port}/pnp_string").write_text(self.ident)
        (f / f"configs/c.1/printer.p{self.port}").symlink_to(f / f"functions/printer.p{self.port}")
        if self.ipp:
            self.speak_ipp()
        self.on = True; self.plugged = time.time()
        (f / "UDC").write_text(f"dummy_udc.{self.port}")
        minor = (f / f"functions/printer.p{self.port}/dev").read_text().split(":")[-1].strip() if (f / f"functions/printer.p{self.port}/dev").exists() else str(self.port)
        self.path = f"/dev/g_printer{minor}"
        self.reader = threading.Thread(target=self.read, daemon=True); self.reader.start()
        return self

    def read(self):
        for _ in range(50):
            if os.path.exists(self.path):
                break
            time.sleep(0.1)
        for _ in range(200):                                  # until the computer has chosen a configuration there is "no such device"
            try:
                fd = os.open(self.path, os.O_RDWR | os.O_NONBLOCK); break
            except OSError:
                time.sleep(0.1)
        else:
            return print("==", self.path, "cannot be opened")
        try:
            while self.on:
                if select.select([fd], [], [], 0.3)[0]:
                    try:
                        self.data += os.read(fd, 65536)
                    except BlockingIOError:
                        time.sleep(0.02)
        except OSError:
            pass
        finally:
            os.close(fd)

    def unplug(self):
        f = self.folder; self.on = False; self.reader.join(3)
        (f / "UDC").write_text("\n")
        if self.ipp:
            for fd in self.ends:
                os.close(fd)
            (f / "configs/c.1/ffs.ipp").unlink(); subprocess.run(["umount", "-l", "/run/ffs"]); (f / "functions/ffs.ipp").rmdir()
        (f / f"configs/c.1/printer.p{self.port}").unlink(); (f / f"functions/printer.p{self.port}").rmdir()
        for d in ("configs/c.1", "strings/0x409", "."):
            (f / d).rmdir() if d != "." else f.rmdir()

    def got(self, seconds=60, quiet=4):
        """Waits until it was sent something and then nothing more."""
        end, size, since = time.time() + seconds, 0, time.time()
        while time.time() < end:
            if len(self.data) != size:
                size, since = len(self.data), time.time()
            elif size and time.time() - since > quiet:
                break
            time.sleep(0.2)
        return self.data

    # ---- IPP over USB: two interfaces 7/1/4, each a pipe to a printer that speaks IPP over TCP

    def speak_ipp(self):
        f = self.folder; (f / "functions/ffs.ipp").mkdir(); os.makedirs("/run/ffs", exist_ok=True)
        subprocess.run(["mount", "-t", "functionfs", "ipp", "/run/ffs"], check=True)
        interface = lambda n: struct.pack("<9B", 9, 4, n, 0, 2, 7, 1, 4, 1)
        end = lambda address, size: struct.pack("<BBBBHB", 7, 5, address, 2, size, 0)
        described = b"".join(b"".join(interface(n) + end(2 * n + 1, size) + end(0x80 | (2 * n + 2), size) for n in (0, 1)) for size in (64, 512))
        described = struct.pack("<5I", 3, 20 + len(described), 3, 6, 6) + described
        text = struct.pack("<H", 0x409) + b"IPP over USB\0"
        ep0 = os.open("/run/ffs/ep0", os.O_RDWR); os.write(ep0, described); os.write(ep0, struct.pack("<4I", 2, 16 + len(text), 1, 1) + text)
        self.ends = [ep0] + [os.open(f"/run/ffs/ep{n}", os.O_RDWR) for n in (1, 2, 3, 4)]
        (f / "configs/c.1/ffs.ipp").symlink_to(f / "functions/ffs.ipp")
        threading.Thread(target=self.answer, args=(ep0,), daemon=True).start()
        for n in (0, 1):
            threading.Thread(target=self.pipe, args=(self.ends[2 * n + 1], self.ends[2 * n + 2]), daemon=True).start()

    def answer(self, ep0):
        try:
            while True:
                event = os.read(ep0, 12)
                if len(event) < 12:
                    continue
                if event[8] == 4:                              # a question to the device: its ID, or nothing
                    kind, request, _, _, length = struct.unpack("<BBHHH", event[:8])
                    if kind & 0x80:
                        text = self.ident.encode(); os.write(ep0, (struct.pack(">H", len(text) + 2) + text)[:length] if request == 0 else b"\0"[:length])
                    else:
                        os.read(ep0, 0)
        except OSError:
            pass

    def pipe(self, out, back):
        link = {"s": None}

        def answers(s):
            try:
                while data := s.recv(16384):
                    if len(data) % 512 == 0:                   # the end of an answer is a packet that is not full
                        os.write(back, data[:-1]); data = data[-1:]
                    os.write(back, data)
            except OSError:
                pass
            link["s"] = None if link["s"] is s else link["s"]
        while True:
            try:
                data = os.read(out, 16384)
            except OSError:
                if not self.on and getattr(self, "plugged", 0):
                    return
                time.sleep(0.2); continue
            if not data:
                continue
            for _ in range(2):
                try:
                    if link["s"] is None:
                        link["s"] = socket.create_connection(("127.0.0.1", self.ipp)); threading.Thread(target=answers, args=(link["s"],), daemon=True).start()
                    link["s"].sendall(data); break
                except OSError:
                    link["s"] = None
