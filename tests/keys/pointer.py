#!/usr/bin/env python3
"""A mouse for a compositor without devices: reads "X Y", "click" and "right" from a pipe. It speaks the protocol of Wayland itself
(wlr-virtual-pointer), and has to stay: an app forgets a pointer that goes away.   usage: pointer.py PIPE WIDTH HEIGHT"""
import os, socket, struct, sys, time

pipe, wide, high = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
wayland = socket.socket(socket.AF_UNIX)
wayland.connect(os.path.join(os.environ["XDG_RUNTIME_DIR"], os.environ["WAYLAND_DISPLAY"]))
def send(who, what, data=b""): wayland.sendall(struct.pack("<II", who, (8 + len(data)) << 16 | what) + data)
def text(s): s = s.encode() + b"\0"; return struct.pack("<I", len(s)) + s + b"\0" * (-len(s) % 4)

send(1, 1, struct.pack("<I", 2)); send(1, 0, struct.pack("<I", 3))      # the list of what there is, and a sign when it is complete
names, data, done = {}, b"", False
while not done:
    data += wayland.recv(65536)
    while len(data) >= 8 and len(data) >= (size := struct.unpack_from("<I", data, 4)[0] >> 16):
        who, what = struct.unpack_from("<I", data)[0], struct.unpack_from("<I", data, 4)[0] & 65535
        if who == 2 and what == 0:
            number, length = struct.unpack_from("<II", data, 8); names[data[16:15 + length].decode()] = number
        done |= who == 3; data = data[size:]
send(2, 0, struct.pack("<I", names["zwlr_virtual_pointer_manager_v1"]) + text("zwlr_virtual_pointer_manager_v1") + struct.pack("<II", 1, 4))
send(4, 0, struct.pack("<II", 0, 5))
now = lambda: int(time.monotonic() * 1000) & 0xFFFFFFFF
def move(x, y): send(5, 1, struct.pack("<IIIII", now(), int(x), int(y), wide, high)); send(5, 4)
def press(button):
    for state in (1, 0): send(5, 2, struct.pack("<III", now(), button, state)); send(5, 4); time.sleep(0.05)
move(1, 1)
while True:
    with open(pipe) as orders:
        for order in orders:
            word = order.split()
            if word == ["click"]: press(272)
            elif word == ["right"]: press(273)
            elif len(word) == 2: move(int(word[0]) - 3, word[1]); time.sleep(0.05); move(*word)
