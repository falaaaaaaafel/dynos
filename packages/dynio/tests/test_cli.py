"""The command `dynio`, as a program of its own, against the real service with fake engines."""
import asyncio
import os
import sys
import unittest
from unittest import mock

from fakes import Service
from dynio import brain

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


async def dynio(*args, typed=""):
    p = await asyncio.create_subprocess_exec(sys.executable, "-B", "-c", "from dynio.cli import main; main()", *args, env={**os.environ, "PYTHONPATH": ROOT},
                                             stdin=asyncio.subprocess.DEVNULL if typed is None else asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE, stderr=asyncio.subprocess.PIPE)
    out, err = await asyncio.wait_for(p.communicate(None if typed is None else typed.encode()), 10)
    return p.returncode, out.decode(), err.decode()


class Command(unittest.TestCase):
    def test_it(self):
        async def go():
            async with Service(ears=["What time is it?"], brain=[[("run_command", {"command": "echo hi"})], "Done it.", [("run_command", {"command": "echo hi"})]], sh="hi") as s:
                self.assertRegex((await dynio("ask", "What time is it?"))[1], r"^It is \d+:\d\d\.\n$")
                self.assertEqual(s.mouth.said, [])
                self.assertIn("state: idle", (await dynio("status"))[1])
                self.assertEqual((await dynio("voices"))[1].count("female"), 5)
                self.assertEqual((await dynio("models"))[1].count("not here"), len(brain.MODELS))
                self.assertEqual((await dynio("voice", "Isaac"))[0], 1)
                self.assertEqual(await dynio("listen"), (0, "", ""))
                await s.until("state", state="speaking")
                await s.until("state", state="idle")
                with mock.patch.object(brain, "choose", lambda wish: "small"), mock.patch.object(brain, "path_of", lambda name: "x"):
                    code, out, _ = await dynio("ask", "Say hi with a command, please", typed="yes\n")
                    self.assertIn("echo hi\nType yes", out)
                    self.assertIn("Done it.", out)
                    before = len(s.computer.ran)
                    self.assertIn("I have left it", (await dynio("ask", "Say hi with a command, please", typed="no\n"))[1])
                    self.assertEqual(len(s.computer.ran), before)
            code, _, err = await dynio("listen")
            self.assertEqual((code, "not running" in err), (1, True))
            self.assertIn("dynio listen", (await dynio("help"))[1])
            self.assertEqual((await dynio("ask"))[0], 1)
        asyncio.run(go())


if __name__ == "__main__":
    unittest.main()
