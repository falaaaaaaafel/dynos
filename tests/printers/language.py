"""Tells from the bytes that reach a printer which language they are in, and turns the two raster languages of AirPrint and
IPP Everywhere back into a picture, so that what comes out can be compared with the page that was printed."""
import re
import struct

# What each language begins with or cannot do without. The first that fits is the answer.
SIGNS = [
    ("PWG raster", rb"\ARaS2"), ("Apple raster (URF)", rb"\AUNIRAST"), ("CUPS raster", rb"\A(3SaR|2SaR|tSaR|RaS3|RaSt)"), ("PCLm", rb"\A%PDF[^\n]*\n%PCLm"), ("JPEG", rb"\A\xff\xd8\xff"),
    ("PDF", rb"\A%PDF|LANGUAGE ?= ?PDF"), ("ESC/P-R (Epson)", rb"ESCPR"), ("HBPL (Dell, Fuji Xerox)", rb"LANGUAGE ?= ?HBPL"), ("Brother raster", rb"\x1b\*b1030m"), ("QPDL/SPL2 (Samsung)", rb"LANGUAGE ?= ?(QPDL|SPL)"),
    ("ZjStream (HP)", rb"JZJZ|ZJZJ"), ("XQX (HP)", rb",XQX"), ("LAVA (Konica)", rb"LAVAFLOW|LANGUAGE ?= ?LAVA|\x01\xa5\xa5"), ("HIPERC (Oki)", rb"LANGUAGE ?= ?HIPERC"), ("SLX (Lexmark)", rb"\A.{0,80}\xa5SLX"),
    ("OAKTECH (HP)", rb"OAKT"), ("DDST (Ricoh)", rb"LANGUAGE ?= ?DDST|DDST|GJET"), ("CAPT (Canon)", rb"\A\xa1\xa1|\A.{0,8}\xa0\xa1"), ("CARPS (Canon)", rb"\A\xcd\xca"), ("KPSL (Kyocera)", rb"LSPK\x1b\$0J"), ("DYMO", rb"\A\x1b{20,}"),
    ("PCL 3 GUI (HP inkjet)", rb"LANGUAGE ?= ?PCL3GUI"), ("PCL XL", rb"\) HP-PCL XL|LANGUAGE ?= ?PCL ?XL"), ("LIDIL (HP)", rb"\A\$|LIDIL"), ("PostScript", rb"%!PS|LANGUAGE ?= ?POSTSCRIPT"),
    ("Canon BJ raster", rb"BJLSTART|\x1b\[K\x02\x00|\A\x1b\[K|<ivec:"), ("Kodak ESP", rb"LockPrinter|Event=StartOfJob|MediaTypeStatus|OJSQ"), ("ESC/POS (receipts)", rb"\x1dv0"),
    ("P-touch (Brother)", rb"\x1bi[aGRzSM]|\A\x00{60,}\x1b@"), ("ZPL (Zebra)", rb"\^XA|~DG"), ("EPL (Zebra)", rb"\A\s*N?\r?\nq|\nGW|\AI8"), ("CPCL (Zebra)", rb"\A! \d"),
    ("PCL", rb"\x1bE|\x1b\*[rbtc]\d|\x1b&"), ("ESC/P (Epson)", rb"\x1b@|\x1b\(G|\x1b\*[\x00-\x49]|\x1bJ|EJL"), ("DYMO", rb"\A[\x00\x1b]*(\x1b\*|\x1b[@BCDLehiq]|\x16)"),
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


def escpr(data):
    """The first page in Epson's ESC/P-R, as pages() gives it: lines of RGB at a place on the paper, in runs like those of TIFF."""
    page = re.search(rb"\x1bj\x16\0\0\0setj(.{4})(.{4})(..)(..)(.{4})(.{4})(.)", data, re.S); width, height = (int.from_bytes(page[n], "big") for n in (5, 6))
    dpi = {0: 360, 1: 720, 2: 300, 3: 600}.get(page[7][0], 0); out = bytearray(b"\xff" * (width * height * 3)); at = page.end()
    while (at := data.find(b"\x1bd", at)) >= 0:
        size = int.from_bytes(data[at + 2:at + 6], "little"); body = data[at + 10:at + 10 + size]
        if data[at + 6:at + 10] != b"dsnd":
            at += 2; continue
        at += 10 + size; x, y, packed, count = struct.unpack(">HHBH", body[:7]); body = body[7:7 + count]; line = bytearray(); k = 0
        while packed and k < len(body):
            n = body[k]; k += 1
            if n < 128:
                line += body[k:k + 3 * (n + 1)]; k += 3 * (n + 1)
            else:
                line += body[k:k + 3] * (257 - n); k += 3
        line = line if packed else body
        if y < height and x + len(line) // 3 <= width:
            out[(y * width + x) * 3:(y * width + x) * 3 + len(line)] = line
    return width, height, dpi, 3, bytes(out)


def picture(page):
    from PIL import Image
    width, height, _, channels, raw = page
    return Image.frombytes("RGB" if channels == 3 else "L", (width, height), raw).convert("RGB")
