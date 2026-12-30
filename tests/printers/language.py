"""Tells from the bytes that reach a printer which language they are in, and turns the two raster languages of AirPrint and
IPP Everywhere back into a picture, so that what comes out can be compared with the page that was printed."""
import re
import struct

# What each language begins with or cannot do without. The first that fits is the answer.
SIGNS = [
    ("PWG raster", rb"\ARaS2"), ("Apple raster (URF)", rb"\AUNIRAST"), ("PDF", rb"\A%PDF"), ("JPEG", rb"\A\xff\xd8\xff"),
    ("ESC/P-R (Epson)", rb"ESCPRLib|ESCPR"), ("HBP (Brother)", rb"LANGUAGE ?= ?HBP"), ("QPDL/SPL2 (Samsung)", rb"LANGUAGE ?= ?(QPDL|SPL)|\A.{0,400}\x00\x00\x00\x00\x1b%-12345X@PJL ENTER"),
    ("ZjStream (HP)", rb"JZJZ|ZJZJ"), ("XQX (HP)", rb",XQX"), ("LAVA (Konica)", rb"\x01\xa5\xa5|LAVAFLOW"), ("HBPL (Dell, Fuji Xerox)", rb"LANGUAGE ?= ?HBPL"),
    ("HIPERC (Oki)", rb"LANGUAGE ?= ?HIPERC"), ("SLX (Lexmark)", rb"LANGUAGE ?= ?SLX|\A.{0,40}SLX"), ("OAKTECH (HP)", rb"OAKT"), ("LJFAST raster (HP)", rb"LANGUAGE ?= ?PCLXLFAST|HP-PCL XL;.*?Copyright Hewlett"),
    ("CAPT (Canon)", rb"\A\xa1\xa1|\xa1\xa0"), ("CARPS (Canon)", rb"\xcd\xca\x10\x00"), ("KPSL (Kyocera)", rb"KPSL|!R! ?|\ALJ "), ("PCL XL", rb"\) HP-PCL XL|LANGUAGE ?= ?PCL ?XL"),
    ("PCL 3 GUI (HP inkjet)", rb"LANGUAGE ?= ?PCL3GUI"), ("LIDIL (HP)", rb"\A\$|LIDIL"), ("PostScript", rb"%!PS|LANGUAGE ?= ?POSTSCRIPT"), ("Canon BJ raster", rb"BJLSTART|\A\x1b\[K|\x1b\(b|\A\xff*\x1b@?\x1b?\[|<ivec:"),
    ("Canon IVEC", rb"ivec"), ("ESC/POS (receipts)", rb"\x1dv0|\x1d\x76\x30"), ("P-touch (Brother)", rb"\x1bi[aGRzA]|\x1b\*b"), ("DYMO", rb"\x1b[BDLE]\x00|\x16"), ("ZPL (Zebra)", rb"\^XA|~DG"),
    ("EPL (Zebra)", rb"\AN?\r?\nq|\nGW|\AI8"), ("PCL", rb"\x1bE|\x1b\*|\x1b&"), ("ESC/P (Epson)", rb"\x1b@|\x1b\(|\x1b\*|\x1bJ|EJL"),
]


def language(data):
    """The name of the language, "text" for plain text, or "" when it is empty or nothing that is known."""
    if not data.strip(b"\0"):
        return ""
    start = data[:60000]
    for name, sign in SIGNS:
        if re.search(sign, start, re.S):
            return name
    return "text" if all(9 <= b < 127 or b == 12 for b in start[:2000]) else ""


def lines(data, at, height, row, pixel, white):
    """The packing both languages share: each line once with how often it repeats, in it runs of equal and of different pixels."""
    out = bytearray(); size = row * height
    while len(out) < size:
        times = data[at] + 1; at += 1; line = bytearray()
        while len(line) < row:
            n = data[at]; at += 1
            if n == 128:
                line += white * (row - len(line)); break
            if n < 128:
                line += data[at:at + pixel] * (n + 1); at += pixel
            else:
                line += data[at:at + pixel * (257 - n)]; at += pixel * (257 - n)
        out += line[:row] * times
    return bytes(out[:size]), at


def pages(data):
    """Every page as (width, height, dots per inch, channels, bytes); one byte for each channel."""
    found = []
    if data[:4] == b"RaS2":
        at = 4
        while at + 1796 <= len(data):
            head = data[at:at + 1796]; at += 1796
            dpi, = struct.unpack(">I", head[276:280]); width, height = struct.unpack(">II", head[372:380])
            bits, depth, row, order, space = struct.unpack(">IIIII", head[384:404])
            raw, at = lines(data, at, height, row, max(1, depth // 8), b"\xff" if space in (18, 19, 1, 20) else b"\0")
            if depth == 1:
                raw = b"".join(bytes(0 if (raw[y * row + (x >> 3)] >> (7 - (x & 7))) & 1 else 255 for x in range(width)) for y in range(height)); depth = 8
            elif space == 3:                       # black ink: 255 is black
                raw = bytes(255 - b for b in raw)
            found.append((width, height, dpi, depth // 8, raw))
    elif data[:8] == b"UNIRAST\0":
        at = 12
        while at + 32 <= len(data):
            depth, _space = data[at], data[at + 1]; width, height, dpi = struct.unpack(">III", data[at + 12:at + 24]); at += 32
            raw, at = lines(data, at, height, width * depth // 8, depth // 8, b"\xff"); found.append((width, height, dpi, depth // 8, raw))
    return found


def picture(page):
    from PIL import Image
    width, height, _, channels, raw = page
    return Image.frombytes("RGB" if channels == 3 else "L", (width, height), raw).convert("RGB")
