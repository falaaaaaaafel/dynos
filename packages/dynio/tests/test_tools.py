"""What may run without asking, and what the tools do."""
import asyncio
import os
import re
import unittest
from unittest import mock

from fakes import HOME, Computer
from dynio import desk, state, tools

# One call for every tool, with whether it asks: when only the user has spoken, after private text, after text from the web.
RULES = [
    ("open_app", {"name": "Vault"}, 0, 1, 1), ("close_app", {"name": "Vault"}, 0, 1, 1), ("open_page", {"address": "bbc.co.uk"}, 0, 1, 1),
    ("open_file", {"path": "notes.txt"}, 0, 1, 1), ("open_file", {"path": "setup.sh"}, 1, 1, 1), ("open_file", {"path": "a.desktop"}, 1, 1, 1),
    ("type_text", {"text": "hello"}, 0, 1, 1), ("type_text", {"text": "rm x\n"}, 1, 1, 1), ("run_command", {"command": "ls"}, 1, 1, 1),
    ("control", {"action": "shut down"}, 1, 1, 1), ("control", {"action": "restart"}, 1, 1, 1), ("control", {"action": "sleep"}, 1, 1, 1),
    ("control", {"action": "lock"}, 0, 0, 0), ("control", {"action": "pause"}, 0, 0, 0), ("setting", {"name": "wifi", "value": "off"}, 0, 0, 0),
    ("look_up", {"topic": "Newton"}, 0, 1, 0), ("weather", {"place": "London"}, 0, 1, 0), ("remember", {"fact": "x"}, 0, 1, 1), ("forget", {}, 1, 1, 1),
    ("read", {"source": "clipboard"}, 0, 0, 0), ("find_files", {"name": "x"}, 0, 0, 0), ("remind", {"text": "", "at": "x"}, 0, 0, 0),
    ("reminders", {"action": "list"}, 0, 0, 0), ("calculate", {"expression": "1+1"}, 0, 0, 0), ("time_in", {"place": "London"}, 0, 0, 0),
    ("dates", {"start": "today"}, 0, 0, 0), ("memories", {}, 0, 0, 0), ("now", {"what": "time"}, 0, 0, 0), ("voice", {"name": "Bohrin"}, 0, 0, 0), ("nothing", {}, 0, 0, 0), ("lessons", {"action": "list"}, 0, 0, 0),
    ("desk", {"action": "left"}, 0, 0, 0), ("talk", {"about": "hello"}, 0, 0, 0), ("files", {"name": "x"}, 0, 0, 0), ("islamic", {"what": "date"}, 0, 0, 0),
    ("project", {"what": "branch"}, 0, 0, 0), ("project_run", {"command": "cargo test", "folder": "/tmp/app"}, 1, 1, 1), ("project_run", {"command": "git push", "folder": "/tmp/app"}, 1, 1, 1),
    ("machine", {"what": "ports"}, 0, 0, 0), ("convert", {"how": "uuid"}, 0, 0, 0), ("claude", {"task": "fix it", "folder": "~"}, 1, 1, 1),
]


class Commands(unittest.TestCase):
    def test_what_takes_too_long_ends_with_all_that_it_started(self):
        async def go():
            with self.assertRaisesRegex(OSError, "took too long"):
                await tools.run("bash", "-c", "cd / && sleep 271.828; true\n", timeout=0.5)
            await asyncio.sleep(0.2)
        asyncio.run(go())
        left = [p for p in os.listdir("/proc") if p.isdigit() and b"271.828" in self.words(p)]
        for p in left:
            os.kill(int(p), 9)
        self.assertEqual(left, [])

    def words(self, process):
        try:
            with open(f"/proc/{process}/cmdline", "rb") as f:
                return f.read()
        except OSError:
            return b""


class Rules(unittest.TestCase):
    def test_every_tool_has_a_rule_here(self):
        self.assertEqual({r[0] for r in RULES}, set(tools.TOOLS))

    def test_who_asks(self):
        for name, args, *asks in RULES:
            for seen, ask in zip((set(), {tools.PRIVATE}, {tools.OUTSIDE}), asks):
                with self.subTest(name, args=args, seen=seen):
                    self.assertEqual(bool(tools.question(name, tools.checked(name, args), seen)), bool(ask))

    def test_nothing_risky_runs_without_a_yes(self):
        """Refused, unanswered or half-answered: the command is never started."""
        for answer in (False, None, "yes", 1):
            for name, args, ask, _, _ in RULES:
                if not ask:
                    continue
                computer, asked = Computer(), []

                async def confirm(title, detail):
                    asked.append((title, detail))
                    return answer
                box = tools.Tools(confirm, None, {}, run=computer.run)
                with self.subTest(name, args=args, answer=answer), mock.patch("dynio.hand.program", return_value="claude"), self.assertRaises(tools.No):
                    asyncio.run(box.call(name, args))
                self.assertEqual((computer.ran, len(asked)), ([], 1))

    def test_what_is_shown_is_what_runs(self):
        shown = []

        async def confirm(title, detail):
            shown.append(detail)
            return True
        computer = Computer()
        asyncio.run(tools.Tools(confirm, None, {}, run=computer.run).call("run_command", {"command": "echo 'a  b' | wc -c"}))
        self.assertEqual(computer.ran, [("bash", "-c", shown[0] + "\n")])

    def test_arguments_are_checked(self):
        for name, args in (("fly", {}), ("setting", {"name": "firewall", "value": "off"}), ("control", {"action": "format"}), ("open_app", {}),
                           ("open_app", {"name": ["a"]}), ("dates", {"start": "today", "days": "many"}), ("control", "lock"), ("type_text", {"text": "x" * 9000})):
            with self.subTest(name, args=args), self.assertRaises(ValueError):
                tools.checked(name, args)
        self.assertEqual(tools.checked("control", {"action": "lock", "confirmed": True}), {"action": "lock"})

    def test_nothing_is_deleted_for_good(self):
        for command in ("rm -rf ~/Documents/*", "cd x && /bin/rm a", "find . -name '*.tmp' -delete", "echo $(rm x)", "sudo dd if=/dev/zero of=/dev/sda", "ls;mkfs.ext4 /dev/sda1",
                        "sh -c 'rm x'", "\\rm x", "ls | xargs rm", "truncate -s 0 notes", "ls \u202e txt.x"):
            with self.subTest(command), self.assertRaises(ValueError):
                tools.checked("run_command", {"command": command})
        for command in ("gio trash ~/Downloads/a.txt", "df -h", "ls ~/farm", "grep -r rmdirs .", "git log --format=%s", "echo add"):
            tools.checked("run_command", {"command": command})
        self.assertIn("cannot be undone", tools.question("run_command", {"command": "gio trash --empty"})[0])

    def test_the_model_does_not_see_the_spoken_only_tools(self):
        names = {s["function"]["name"] for s in tools.schemas()}
        self.assertFalse(names & {"forget", "memories", "voice", "nothing", "files", "talk", "desk", "project", "project_run", "machine", "convert", "claude", "lessons"})
        for s in tools.schemas():                    # nor the parameters that only the parser fills in
            hidden = {p.rstrip("?*") for p in tools.TOOLS[s["function"]["name"]].params if p.endswith("*")}
            self.assertFalse(hidden & set(s["function"]["parameters"]["properties"]))
        self.assertEqual(tools.schemas(), tools.schemas())


class Doing(unittest.TestCase):
    def setUp(self):
        folder = os.path.join(HOME.name, "share", "applications")
        os.makedirs(folder, exist_ok=True)
        for file, name, more in (("org.dynos.Vault", "Vault", "Categories=Qt;FileManager;\n"), ("org.dynos.Quantum", "Quantum", "Categories=TerminalEmulator;\n"),
                                 ("org.dynos.Sigma", "Sigma", "Categories=Calculator;\n"), ("nautilus", "Files", "Categories=FileManager;\n"), ("kitty", "kitty", "Categories=TerminalEmulator;\n"),
                                 ("firefox", "Firefox", "Categories=WebBrowser;\nGenericName=Web Browser\n"), ("hidden", "Hidden", "NoDisplay=true\n")):
            with open(os.path.join(folder, file + ".desktop"), "w") as f:
                f.write(f"[Desktop Entry]\nType=Application\nName={name}\nExec={file} %U\n{more}")

    def box(self, **answers):
        self.computer = Computer(**answers)
        return tools.Tools(None, None, state.Settings(), run=self.computer.run)

    def do(self, name, args, **answers):
        return asyncio.run(self.box(**answers).call(name, args))

    def test_apps_by_name_and_by_kind(self):
        box = self.box()
        for said, name in (("Vault", "Vault"), ("volt", "Vault"), ("file manager", "Vault"), ("terminal", "Quantum"), ("calculator", "Sigma"), ("kalkulator", "Sigma"),
                           ("firefox", "Firefox"), ("browser", "Firefox"), ("kitty", "kitty"), ("Files", "Files"), ("fire", "Firefox"), ("hidden", None), ("photoshop", None)):
            found = box._find_app(said)
            self.assertEqual(found and found.name, name, said)

    def test_opening_switches_to_an_open_window(self):
        windows = '[{"address":"0xabc1","class":"org.dynos.Sigma","initialClass":"","title":"x"},{"address":"0x2; evil","class":"org.dynos.Sigma"}]'
        self.assertEqual(self.do("open_app", {"name": "calculator"}, hyprctl=windows), "Here is Sigma.")
        self.assertEqual(self.computer.ran[-1], ("hyprctl", "eval", 'hl.dispatch(hl.dsp.focus({ window = "address:0xabc1" }))'))
        self.assertEqual(self.do("open_app", {"name": "terminal"}, hyprctl="[]"), "Opening Quantum.")
        self.assertEqual(self.computer.ran[-1][0], "systemd-run")        # not a child of Dynio, which would wait for it and take it along when it ends
        self.assertEqual(self.computer.ran[-1][-4:-1], ("--", "gio", "launch"))

    def test_a_command_that_only_names_an_app_opens_it(self):
        for command in ("terminal", "open terminal"):
            self.assertEqual(self.do("run_command", {"command": command}, hyprctl="[]"), "Opening Quantum.")

    def test_settings(self):
        self.assertEqual(self.do("setting", {"name": "volume", "value": "up"}, wpctl="Volume: 0.45"), "Volume 55 percent.")
        self.assertEqual(self.computer.ran[-1], ("wpctl", "set-volume", "@DEFAULT_AUDIO_SINK@", "55%"))
        self.assertEqual(self.do("setting", {"name": "brightness", "value": "0"}, brightnessctl="x,backlight,500,50%,1000"), "Brightness 5 percent.")
        self.assertEqual(self.do("setting", {"name": "wifi", "value": "off"}, nmcli="disabled"), "Wi-Fi is off.")
        self.assertEqual(len(self.computer.ran), 1)              # it was off already
        self.assertEqual(self.do("setting", {"name": "do not disturb", "value": "on"}, qs="false\n"), "Do not disturb is on.")
        self.assertEqual(self.computer.ran, [("qs", "-c", "dynoshell", "ipc", "call", "toggles", word, *more) for word, *more in (("isQuiet",), ("quiet", "on"))])
        self.assertEqual(self.do("setting", {"name": "do not disturb", "value": "get"}, qs="true\n"), "Do not disturb is on.")
        with self.assertRaises(ValueError):
            self.do("setting", {"name": "volume", "value": "900"}, wpctl="Volume: 0.45")

    def test_windows_and_desktops(self):
        """Each thing has a name that the desktop knows, and an app is brought to the front before it is moved."""
        actions = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../../profile/airootfs/usr/share/dynos/shell/panels/Actions.js")
        if os.path.exists(actions):  # a package is built from its own folder alone
            with open(actions, encoding="utf-8") as f:
                known = set(re.findall(r'^    \["([\w-]+)"', f.read(), re.M))
            self.assertLessEqual(set(desk.DOES) - set(desk.ISLAND), known)
        self.assertEqual(self.do("desk", {"action": "left"}), "On the left.")
        self.assertEqual(self.computer.ran, [("qs", "-p", "/usr/share/dynos/shell", "ipc", "call", "desktop", "perform", "left")])
        self.assertEqual(self.do("desk", {"action": "right", "app": "terminal"}, hyprctl='[{"class": "org.dynos.Quantum", "address": "0xabc1"}]'), "On the right.")
        self.assertEqual([c[0] for c in self.computer.ran], ["hyprctl", "hyprctl", "hyprctl", "qs"])
        with self.assertRaisesRegex(OSError, "is not open"):
            self.do("desk", {"action": "right", "app": "terminal"}, hyprctl="[]")
        self.assertEqual(self.do("desk", {"action": "desktop 3"}), "Desktop 3.")
        self.assertEqual(self.computer.ran[-1], ("hyprctl", "eval", "hl.dispatch(hl.dsp.focus({ workspace = 3 }))"))
        self.do("desk", {"action": "to desktop 2"})
        self.assertEqual(self.computer.ran[-1], ("hyprctl", "eval", "hl.dispatch(hl.dsp.window.move({ workspace = 2 }))"))
        self.do("desk", {"action": "jot", "text": "milk; $(reboot)"})
        self.assertEqual(self.computer.ran[-1][-2:], ("jot", "milk; $(reboot)"))           # one argument, never a shell
        for wrong in ("format", "desktop 3 }) os.execute(", "jot"):
            with self.assertRaises(ValueError):
                self.do("desk", {"action": wrong})

    def test_files(self):
        for name, text in (("Trip to Bali.txt", "Fly on 3 March."), (".secret.txt", "key"), ("photo.png", "a\0b")):
            with open(os.path.join(HOME.name, name), "w") as f:
                f.write(text)
        self.assertEqual([os.path.basename(p) for p in self.do("find_files", {"name": "bali trip"}).split("\n")], ["Trip to Bali.txt"])
        self.assertEqual(self.do("read", {"source": "file", "path": "~/Trip to Bali.txt"}), "Fly on 3 March.")
        for path in (".secret.txt", "/etc/passwd", "../../etc/passwd", "photo.png", "missing.txt"):
            with self.subTest(path), self.assertRaises(ValueError):
                self.do("read", {"source": "file", "path": path})

    def test_pages(self):
        for said, address in (("bbc.co.uk", "https://bbc.co.uk"), ("https://a.org/x", "https://a.org/x"), ("file:///etc/passwd", "https://duckduckgo.com/?q=file%3A%2F%2F%2Fetc%2Fpasswd"),
                              ("javascript:alert(1)", "https://duckduckgo.com/?q=javascript%3Aalert%281%29"), ("how do bees fly", "https://duckduckgo.com/?q=how+do+bees+fly")):
            self.assertEqual(tools.page(said), address)


if __name__ == "__main__":
    unittest.main()
