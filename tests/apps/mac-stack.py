"""gdb -batch -p PID -x mac-stack.py: where each thread of a Mac app in Darling stands. gdb knows only the programs of Linux; the
code of a Mac app lies in Mach-O files, which keep the frame pointer, so that the way back can be walked and named from their own
lists of symbols. It works for a core as well (-c)."""
import bisect
import os
import re
import struct

import gdb

FRAMES, THREADS = 40, 40
tables = {}


def places():
    pid = gdb.selected_inferior().pid
    rows = []
    if pid and os.path.exists(f"/proc/{pid}/maps"):
        for row in open(f"/proc/{pid}/maps"):
            m = re.match(r"([0-9a-f]+)-([0-9a-f]+) (\S+) ([0-9a-f]+) \S+ \d+\s*(.*)", row)
            rows.append((int(m[1], 16), int(m[2], 16), int(m[4], 16), m[5]))
        return rows
    for row in gdb.execute("info proc mappings", to_string=True).splitlines():
        m = re.match(r"\s*0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+0x[0-9a-f]+\s+0x([0-9a-f]+)\s+(?:[rwxsp-]{4,5}\s+)?(/.*)", row)
        if m:
            rows.append((int(m[1], 16), int(m[2], 16), int(m[3], 16), m[4]))
    return rows


def opened(path):
    pid, home = gdb.selected_inferior().pid, "/home/mac/.local/share/dynos/mac"
    for at in (path, f"/proc/{pid}/root{path}", f"{home}/darling/libexec/darling{path}", f"{home}/prefix{path}"):
        if os.path.isfile(at):
            return open(at, "rb")
    raise OSError(path)


def table(path):
    """(addresses, names, segments, where this processor's part begins in the file) of a Mach-O file"""
    if path in tables:
        return tables[path]
    tables[path] = None
    try:
        with opened(path) as f:
            data = f.read()
    except OSError:
        return None
    start = 0
    if data[:4] == b"\xca\xfe\xba\xbe":
        for i in range(struct.unpack(">I", data[4:8])[0]):
            kind, _, at, _, _ = struct.unpack(">5I", data[8 + 20 * i:28 + 20 * i])
            if kind == 0x01000007:
                start = at
    wide = data[start:start + 4] == b"\xcf\xfa\xed\xfe"
    if not wide and data[start:start + 4] != b"\xce\xfa\xed\xfe":
        return None
    count, at, segments, found = struct.unpack("<I", data[start + 16:start + 20])[0], start + (32 if wide else 28), [], []
    for _ in range(count):
        kind, length = struct.unpack("<2I", data[at:at + 8])
        if kind == 0x19:
            segments.append(struct.unpack("<4Q", data[at + 24:at + 56]))
        elif kind == 1:
            segments.append(struct.unpack("<4I", data[at + 24:at + 40]))
        elif kind == 2:
            where, many, names, _ = struct.unpack("<4I", data[at + 8:at + 24])
            step = 16 if wide else 12
            for i in range(many):
                name, type_, _, _, value = struct.unpack("<IBBHQ" if wide else "<IBBHI", data[start + where + step * i:start + where + step * (i + 1)])
                if not type_ & 0xE0 and type_ & 0x0E == 0x0E and value:
                    end = data.find(b"\0", start + names + name)
                    found.append((value, data[start + names + name:end].decode("utf-8", "replace")))
        at += length
    found.sort()
    tables[path] = ([a for a, _ in found], [n for _, n in found], segments, start)
    return tables[path]


def named(address, rows):
    for low, high, offset, path in rows:
        if low <= address < high:
            short = os.path.basename(path) or "?"
            known = table(path) if path.startswith("/") else None
            if known:
                at = address - low + offset - known[3]
                for vm, _, begin, length in known[2]:
                    if begin <= at < begin + length:
                        i = bisect.bisect_right(known[0], vm + at - begin) - 1
                        return f"{known[1][i]} + {vm + at - begin - known[0][i]}  ({short})" if i >= 0 else f"0x{vm + at - begin:x}  ({short})"
                return f"offset 0x{at:x}  ({short})"
            said = gdb.execute(f"info symbol 0x{address:x}", to_string=True).strip()
            return (said.split(" in section")[0] if "No symbol" not in said else f"0x{address:x}") + f"  ({short})"
    return f"0x{address:x}"


def walk(rows, memory):
    read = lambda register: int(gdb.parse_and_eval(f"(unsigned long)${register}")) & (1 << 64) - 1
    at, frame, seen = read("rip"), read("rbp"), 0
    print("    " + named(at, rows))
    # The first frame of a leaf, or of a call of Linux, has not put its frame down yet: what lies on the stack may still name it.
    while frame and frame % 8 == 0 and seen < FRAMES:
        try:
            before, back = struct.unpack("<2Q", bytes(memory.read_memory(frame, 16)))
        except gdb.MemoryError:
            break
        if not back:
            break
        print("    " + named(back - 1, rows))
        if before <= frame:
            break
        frame, seen = before, seen + 1


def main():
    rows, memory = places(), gdb.selected_inferior()
    print(f"STACKS of {memory.pid}, {len(rows)} places, {len(memory.threads())} threads")
    crashed = gdb.selected_thread()
    for thread in ([crashed] if crashed else []) + [t for t in sorted(memory.threads(), key=lambda t: t.num) if not crashed or t.num != crashed.num][:THREADS]:
        thread.switch()
        print(f"  thread {thread.num} {thread.name or ''}")
        try:
            walk(rows, memory)
        except gdb.error as e:
            print("    " + str(e))


main()
