#!/usr/bin/env python3
"""A print server of the years before AirPrint: it says nothing by itself, but answers when all are asked (SNMP v1, by broadcast).
  jetdirect.py ADDRESS DEVICE-ID       ADDRESS is one that this machine has; pages go to port 9100, which somebody else listens on"""
import select
import socket
import sys

ADDRESS, IDENT = sys.argv[1:]
PRINTER = bytes([0x2B, 6, 1, 2, 1, 25, 3, 1, 5])                          # hrDevicePrinter
ANSWERS = {bytes([0x2B, 6, 1, 2, 1, 25, 3, 2, 1, 2, 1]): (6, PRINTER),    # hrDeviceType.1
           bytes([0x2B, 6, 1, 2, 1, 25, 3, 2, 1, 3, 1]): (4, b"hp LaserJet 4200"),     # hrDeviceDescr.1
           bytes([0x2B, 6, 1, 4, 1, 0x95, 0x0B, 1, 2, 1, 2, 1, 1, 3, 1]): (4, IDENT.encode())}      # ppmPrinterIEEE1284DeviceId.1


def put(kind, body):
    size = len(body)
    return bytes([kind]) + (bytes([size]) if size < 128 else bytes([0x82, size >> 8, size & 255])) + body


def parts(data):
    """The parts of one BER value: [(kind, body), …]."""
    out, at = [], 0
    while at < len(data):
        kind, size, at = data[at], data[at + 1], at + 2
        if size & 128:
            size, at = int.from_bytes(data[at:at + (size & 127)], "big"), at + (size & 127)
        out.append((kind, data[at:at + size])); at += size
    return out


def answer(data):
    (_, version), (_, community), (_, request) = parts(parts(data)[0][1])
    number, _, _, asked = parts(request); name = parts(parts(asked[1])[0][1])[0][1]
    kind, value = ANSWERS.get(name, (5, b""))
    status = b"\0" if name in ANSWERS else b"\2"
    return put(0x30, put(2, version) + put(4, community) + put(0xA2, put(2, number[1]) + put(2, status) + put(2, b"\0" if name in ANSWERS else b"\1") + put(0x30, put(0x30, put(6, name) + put(kind, value)))))


def main():
    ears = []
    for address in ("", ADDRESS):                                         # all hear the question, the printer's own address answers
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1); s.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1); s.bind((address, 161)); ears.append(s)
    while True:
        for s in select.select(ears, [], [])[0]:
            data, who = s.recvfrom(2000)
            try:
                ears[1].sendto(answer(data), who)
            except (ValueError, IndexError):
                pass


if __name__ == "__main__":
    main()
