"""Tests the rules for choosing space, with the disk layout of the MacBookPro15,4 (4096-byte sectors)."""
import os
import sys
import unittest

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "../profile/airootfs/usr/local/lib/dynos"))
import space  # noqa: E402

G = 10 ** 9 // 4096
EFI, APFS = space.ESP, "7C3457EF-0000-11AA-AA11-00306543ECAC"
DATA, LINUX = "EBD0A0A2-B9E5-4433-87C0-68B6B72699C7", "0FC63DAF-8483-4772-8E79-3D69D8477DE4"


def disk(*contents, end=251):
    partitions, pos = [], 6
    for n, (kind, gb, name) in enumerate(contents, 1):
        if kind:
            partitions.append({"node": "/dev/nvme0n1p%d" % n, "start": pos, "size": int(gb * G), "type": kind, "name": name})
        pos += int(gb * G)
    return {"partitiontable": {"label": "gpt", "device": "/dev/nvme0n1", "sectorsize": 4096,
                               "firstlba": 6, "lastlba": end * G, "partitions": partitions}}


class SpaceTest(unittest.TestCase):
    mac = [(EFI, .3146, "EFI"), (APFS, 134.7, ""), (DATA, 16, "UNTITLED")]

    def test_current_layout(self):
        """100 GB free after UNTITLED: offer both together, and the free space alone."""
        p = space.choices(disk(*self.mac))
        self.assertEqual([x["erase"] for x in p], [["/dev/nvme0n1p3"], []])
        self.assertTrue(99 < p[1]["size"] / 1e9 < 101 and 115 < p[0]["size"] / 1e9 < 117)

    def test_apple_and_efi_are_never_offered(self):
        for extra in ([], [(DATA, 100, "WINDOWS")], [(LINUX, 60, "x"), (APFS, 30, "")]):
            for x in space.choices(disk(*self.mac, *extra)):
                self.assertFalse({"/dev/nvme0n1p1", "/dev/nvme0n1p2"} & set(x["erase"]))
                self.assertGreater(x["start"], int(135 * G))

    def test_does_not_cross_protected_partitions(self):
        p = space.choices(disk((EFI, .3, "EFI"), (DATA, 45, "A"), (APFS, 100, ""), (DATA, 50, "B")))
        self.assertEqual([x["erase"] for x in p], [["/dev/nvme0n1p2"], ["/dev/nvme0n1p4"], ["/dev/nvme0n1p4"], []])

    def test_unknown_types_are_protected(self):
        unknown = "AAAAAAAA-1111-2222-3333-444444444444"
        self.assertEqual(space.choices(disk(*self.mac, (unknown, 99.5, "?"), end=251)), [])

    def test_dynos_efi_can_be_replaced_on_reinstall(self):
        p = space.choices(disk(*self.mac, (EFI, .5, "DYNOS-EFI"), (LINUX, 99, "DYNOS")))
        self.assertIn(["/dev/nvme0n1p3", "/dev/nvme0n1p4", "/dev/nvme0n1p5"], [x["erase"] for x in p])

    def test_1mib_alignment_and_too_small(self):
        for x in space.choices(disk(*self.mac)):
            self.assertEqual((x["start"] % 256, (x["end"] + 1) % 256), (0, 0))
        self.assertEqual(space.choices(disk(*self.mac, end=170)), [])

    def test_installer_on_ssd_does_not_erase_itself(self):
        """dynos.iso is on UNTITLED, which is mounted; the boot loader is on DYNOSBOOT."""
        t = disk(*self.mac, (DATA, 1, "DYNOSBOOT"))
        info = {"/dev/nvme0n1p3": {"label": "UNTITLED", "fstype": "exfat", "mountpoints": ["/run/archiso/img_dev"]},
                "/dev/nvme0n1p4": {"label": "DYNOSBOOT", "fstype": "vfat", "mountpoints": [None]}}
        p = space.choices(t, info)
        self.assertEqual([x["erase"] for x in p], [[]])
        self.assertTrue(98 < p[0]["size"] / 1e9 < 100)

    def test_picture_shows_what_stays(self):
        """The bar in the installer: the choice is one block, nothing else is lost from sight, and sizes add up."""
        together, alone = space.choices(disk(*self.mac))
        self.assertEqual([x["name"] for x in together["picture"]], ["macOS", "dynOS"])
        self.assertEqual([x["name"] for x in alone["picture"]], ["macOS", "UNTITLED", "dynOS"])
        for t in (disk(*self.mac), disk((EFI, .3, "EFI"), (DATA, 45, "A"), (APFS, 100, ""), (DATA, 50, "B")), disk((None, 60, ""), (APFS, 100, ""))):
            for x in space.choices(t):
                ours = [y for y in x["picture"] if y["kind"] == "dynos"]
                self.assertEqual([y["size"] for y in ours], [x["size"]])
                self.assertEqual(len([y for y in x["picture"] if y["kind"] == "macos"]), 1)
                whole = t["partitiontable"]["lastlba"] * 4096
                self.assertTrue(whole - 2 * space.GIB < sum(y["size"] for y in x["picture"]) <= whole)

    def test_mbr_is_refused(self):
        t = disk(*self.mac)
        t["partitiontable"]["label"] = "dos"
        self.assertEqual(space.choices(t), [])


if __name__ == "__main__":
    unittest.main()
