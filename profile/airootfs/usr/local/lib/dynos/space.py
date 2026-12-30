#!/usr/bin/env python3
"""Decides where DynOS may be installed. It only calculates and never writes anything.

Apple partitions, EFI partitions, and unknown types are always protected.
Only Windows/Linux data partitions and adjacent free space are offered.
"""
import json
import subprocess
import sys

GIB = 1024 ** 3
MINIMUM = 40 * GIB
APPLE = "-11AA-AA11-00306543ECAC"
ESP = "C12A7328-F81F-11D2-BA4B-00A0C93EC93B"
ERASABLE = {
    "EBD0A0A2-B9E5-4433-87C0-68B6B72699C7",  # Windows data, exFAT
    "DE94BBA4-06D1-4D40-A16A-BFD50179D6AC",  # Windows recovery
    "E3C9E316-0B5C-4DB8-817D-F92DF00215AE",  # Microsoft reserved
    "0FC63DAF-8483-4772-8E79-3D69D8477DE4",  # Linux data
    "4F68BCE3-E8CD-4DB1-96E7-FBCAF984B709",  # Linux root x86-64
}


def can_erase(p, i):
    # The installer may run from the same SSD: do not offer partitions that are in use.
    if any(i.get("mountpoints") or []) or i.get("label") == "DYNOSBOOT":
        return False
    kind = p.get("type", "").upper()
    if kind.endswith(APPLE):
        return False
    if kind == ESP:
        return p.get("name") == "DYNOS-EFI"  # only the EFI partition that DynOS itself made
    return kind in ERASABLE


def choices(table, info=None, minimum=MINIMUM):
    """table: output of `sfdisk --json`. info: {node: {"label", "fstype", "mountpoints"}}."""
    info = info or {}
    t = table["partitiontable"]
    if t.get("label") != "gpt":
        return []
    sector = t.get("sectorsize", 512)
    mib = 1024 ** 2 // sector
    runs, current, position = [], [], t["firstlba"]
    for p in sorted(t.get("partitions", []), key=lambda x: x["start"]):
        if p["start"] - position >= mib:
            current.append({"start": position, "end": p["start"] - 1, "node": None})
        end = p["start"] + p["size"] - 1
        if can_erase(p, info.get(p["node"], {})):
            current.append({"start": p["start"], "end": end, "node": p["node"]})
        else:
            runs.append(current)
            current = []
        position = max(position, end + 1)
    if t["lastlba"] - position + 1 >= mib:
        current.append({"start": position, "end": t["lastlba"], "node": None})
    runs.append(current)

    def describe(b):
        if b["node"] is None:
            return "free space"
        i = info.get(b["node"], {})
        return "%s (%s)" % (i.get("label") or "no name", i.get("fstype") or "unknown format")

    result = []
    for r in runs:
        for blocks in ([r] if len(r) > 1 else []) + [[b] for b in r]:
            start = -(-blocks[0]["start"] // mib) * mib
            end = (blocks[-1]["end"] + 1) // mib * mib - 1
            size = (end - start + 1) * sector
            if size < minimum:
                continue
            result.append({
                "id": "%s:%d:%d" % (t["device"], start, end),
                "disk": t["device"], "sector": sector, "start": start, "end": end,
                "size": size,
                "erase": [b["node"] for b in blocks if b["node"]],
                "contents": [describe(b) for b in blocks if b["node"]],
            })
    return result


def _json(*command):
    return json.loads(subprocess.run(command, check=True, capture_output=True, text=True).stdout)


def read_disks():
    """All choices on this computer's internal disks, except the medium that DynOS live runs from."""
    result = []
    columns = "NAME,PATH,TYPE,LABEL,FSTYPE,MOUNTPOINTS,RM,HOTPLUG,RO"
    for d in _json("lsblk", "--json", "-o", columns)["blockdevices"]:
        children = d.get("children") or []
        if d["type"] != "disk" or d["rm"] or d["hotplug"] or d["ro"] or any(d.get("mountpoints") or []) or d["name"].startswith(("zram", "loop")):
            continue
        try:
            table = _json("sfdisk", "--json", d["path"])
        except subprocess.CalledProcessError:
            continue
        result += choices(table, {x["path"]: x for x in children})
    return result


def main(args):
    if args == ["list"]:
        print(json.dumps(read_disks(), indent=1))
    elif len(args) == 2 and args[0] == "check":
        for p in read_disks():
            if p["id"] == args[1]:
                print(p["disk"], p["sector"], p["start"], p["end"], *p["erase"])
                return 0
        print("This choice is no longer on the disk.", file=sys.stderr)
        return 1
    elif len(args) == 3 and args[0] == "find":
        for p in _json("sfdisk", "--json", args[1])["partitiontable"]["partitions"]:
            if p["start"] == int(args[2]):
                print(p["node"])
                return 0
        return 1
    else:
        print("Usage: space.py list | check ID | find DISK SECTOR", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
