"""The language model module against a small stand-in for llama-server."""
import asyncio
import hashlib
import io
import json
import os
import stat
import sys
import tempfile
import unittest
from unittest import mock

from fakes import HOME, Server
from dynio import brain, speech, tools


class Llama:
    """Speaks just enough HTTP. `chunks` is what the model writes."""

    def __init__(self, *chunks, status=200):
        self.chunks, self.status, self.asked = chunks, status, []

    async def __call__(self, reader, writer):
        head = (await reader.readuntil(b"\r\n\r\n")).decode()
        size = int(head.lower().split("content-length: ")[1].split("\r")[0])
        self.asked.append((head.split()[1], json.loads(await reader.readexactly(size) or b"null")))
        writer.write(f"HTTP/1.1 {self.status} X\r\nTransfer-Encoding: chunked\r\n\r\n".encode())
        body = b"".join(b"data: " + json.dumps(c, ensure_ascii=False).encode() + b"\n\n" for c in self.chunks) + b"data: [DONE]\n\n"
        for i in range(0, len(body), 7):                 # cut in the middle of words and letters
            part = body[i:i + 7]
            writer.write(f"{len(part):x}\r\n".encode() + part + b"\r\n")
        writer.write(b"0\r\n\r\n")
        writer.close()


def delta(**fields):
    return {"choices": [{"delta": fields}]}


class Http(unittest.TestCase):
    def chat(self, llama):
        async def go():
            server = brain.Server(runtime=HOME.name)
            if os.path.exists(server.socket):
                os.remove(server.socket)
            async with await asyncio.start_unix_server(llama, server.socket):
                got = []
                return await server.chat([{"role": "user", "content": "hi"}], got.append), got
        return asyncio.run(go())

    def test_text_comes_in_pieces(self):
        (text, calls), got = self.chat(Llama(delta(content="Café "), delta(content="こんにちは"), delta()))
        self.assertEqual((text, calls, got), ("Café こんにちは", [], ["Café ", "こんにちは"]))

    def test_tool_calls_are_put_together(self):
        call = lambda i, **f: delta(tool_calls=[{"index": i, **({"id": f"c{i}"} if "name" in f else {}), "function": f}])
        (_, calls), _ = self.chat(Llama(call(0, name="setting", arguments='{"name":"vol'), call(0, arguments='ume","value":"30"}'), call(1, name="control", arguments='{"action":"lock"}')))
        self.assertEqual(calls, [("c0", "setting", '{"name":"volume","value":"30"}'), ("c1", "control", '{"action":"lock"}')])

    def test_what_is_asked_for(self):
        llama = Llama(delta(content="x"))
        self.chat(llama)
        where, asked = llama.asked[0]
        self.assertEqual((where, asked["tool_choice"], asked["tools"], asked["temperature"]), ("/v1/chat/completions", "auto", tools.schemas(), 0))

    def test_faults_are_said_plainly(self):
        for llama in (Llama(status=500), Llama({"error": {"message": "secret path"}})):
            with self.assertRaises(OSError) as caught:
                self.chat(llama)
            self.assertEqual(str(caught.exception), "My language model could not answer that.")


class Choosing(unittest.TestCase):
    def choose(self, wish, here, free):
        return brain.choose(wish, here.__contains__, lambda: free)

    def test_never_more_than_fits(self):
        small, large = brain.MODELS["small"].needs, brain.MODELS["large"].needs
        self.assertLess(small, large)
        self.assertEqual(self.choose("auto", ["small", "large"], large), "large")
        self.assertEqual(self.choose("auto", ["small", "large"], large - 1), "small")
        self.assertEqual([brain.advise(w, lambda: free) for w, free in (("auto", large), ("auto", large - 1), ("small", 99999), ("large", 0))], ["large", "small", "small", "large"])
        self.assertEqual(self.choose("small", ["small", "large"], 99999), "small")
        for wish, here, free in (("auto", ["small", "large"], small - 1), ("large", ["large", "small"], large - 1)):
            with self.assertRaisesRegex(OSError, "not enough free memory"):
                self.choose(wish, here, free)
        with self.assertRaises(brain.NoModel):
            self.choose("auto", [], 99999)

    def test_every_model_leaves_room_for_the_desktop(self):
        """The weights fit in what is asked for, and the voice (0.7 GB) fits on top on an 8 GB computer."""
        for m in brain.MODELS.values():
            self.assertLess(m.needs, 8000 - 700 - 1500)
            self.assertRegex(m.sha256, "^[0-9a-f]{64}$")
            self.assertRegex(m.url, "^https://huggingface.co/[^/]+/[^/]+/resolve/[0-9a-f]{40}/")       # a fixed version, not "main"


FAKE = """#!{python}
import http.server, json, os, socketserver, sys, time
given = dict(zip(sys.argv[1:], sys.argv[2:]))
note = lambda text: print(text, file=open(given["-m"] + ".log", "a"))
note("started")
time.sleep(0.3)


class Handler(http.server.BaseHTTPRequestHandler):
    address_string = lambda self: ""
    log_message = lambda self, *a: None

    def do_GET(self):
        self.answer({{}})

    def do_POST(self):
        asked = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        note(self.path)
        if "save" in self.path:
            open(os.path.join(given["--slot-save-path"], asked["filename"]), "w").close()
        self.answer({{"prompt": "instructions " + "\\x01" + " end"}})

    def answer(self, data):
        body = json.dumps(data).encode()
        self.send_response(200)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)


socketserver.UnixStreamServer(given["--host"], Handler).serve_forever()
"""


class Starting(unittest.TestCase):
    def test_it(self):
        """An interrupted start goes on, the instructions are read once, and only the user can open the socket."""
        with tempfile.TemporaryDirectory() as folder:
            program, model = os.path.join(folder, "llama"), os.path.join(folder, "model")
            with open(program, "w") as f:
                f.write(FAKE.format(python=sys.executable))
            os.chmod(program, 0o700)
            server = brain.Server(program, folder, os.path.join(folder, "cache"))

            async def go():
                first = asyncio.ensure_future(server.start("small", model))
                await asyncio.sleep(0.1)
                first.cancel()
                await asyncio.gather(first, return_exceptions=True)
                await server.start("small", model)
                self.assertEqual(stat.S_IMODE(os.stat(server.socket).st_mode), 0o600)
                await server.start("small", model)
                await server.stop()
                await server.start("small", model)
                await server.stop()
            asyncio.run(go())
            with open(model + ".log") as f:
                self.assertEqual(f.read().split(), ["started", "/apply-template", "/completion", "/slots/0?action=save", "started", "/apply-template", "/slots/0?action=restore"])
            self.assertIsNone(server.process)


class Fetching(unittest.TestCase):
    DATA = bytes(range(256)) * 20

    def fetch(self, *parts, begin=b"", status=206):
        """parts: what each request gives before the line breaks."""
        model = brain.Model("Test", "test.gguf", len(self.DATA), hashlib.sha256(self.DATA).hexdigest(), "https://example.org/x", "MIT", 1)
        folder = brain.folders()[0]
        os.makedirs(folder, exist_ok=True)
        part, whole = os.path.join(folder, "test.gguf.part"), os.path.join(folder, "test.gguf")
        for p in (part, whole):
            if os.path.exists(p):
                os.remove(p)
        with open(part, "wb") as f:
            f.write(begin)
        answers = [io.BytesIO(p) for p in parts]
        for a in answers:
            a.status = status
        with mock.patch.dict(brain.MODELS, test=model), mock.patch.object(brain.urllib.request, "urlopen", side_effect=answers) as opened, mock.patch.object(brain.time, "sleep"), \
                mock.patch.object(brain.shutil, "disk_usage", return_value=mock.Mock(free=10 ** 12)):
            try:
                brain.fetch_model("test")
            finally:
                self.asked = [c[0][0].get_header("Range") for c in opened.call_args_list]
                self.left = os.path.exists(part)
            return open(whole, "rb").read()

    def test_goes_on_where_it_stopped(self):
        self.assertEqual(self.fetch(self.DATA[1000:3000], self.DATA[3000:], begin=self.DATA[:1000]), self.DATA)
        self.assertEqual(self.asked, ["bytes=1000-", "bytes=3000-"])
        self.assertEqual(self.fetch(self.DATA, begin=self.DATA[:1000], status=200), self.DATA)       # a server that starts anew
        with self.assertRaisesRegex(OSError, "continues from here"):
            self.fetch(self.DATA[:10], *[b""] * 6)

    def test_leaves_half_of_the_line_to_others(self):
        for others, share in (0, 1), (200_000, 0.5):
            now, total, done, rested = [0.0], [0], 0, []
            def rest(s): rested.append(s); now[0] += s; total[0] += others * s
            manners = brain.Manners(lambda: total[0], lambda: now[0], rest)
            for i in range(400):                    # pieces of 256 KB on a line of 5 MB a second
                took = 262144 / (5e6 - others)
                now[0] += took; total[0] += 1.04 * 262144 + others * took; done += 262144
                manners.took(262144)
            self.assertAlmostEqual(done / now[0] / (5e6 - others), share, delta=0.07)     # the first second is not known yet

    def test_a_wrong_file_is_thrown_away(self):
        with self.assertRaisesRegex(OSError, "damaged"):
            self.fetch(self.DATA[:-1] + b"x")
        self.assertFalse(self.left)


class Talking(unittest.TestCase):
    def talk(self, *answers, results=None):
        class Box:
            ran = []

            async def call(self, name, args):
                self.ran.append((name, args))
                return (results or {}).get(name, "Done.")

            def new_conversation(self):
                pass
        box, server, said = Box(), Server(*answers), []
        box.ran = []
        conversation = brain.Conversation(server, box)
        self.conversation, self.server, self.box = conversation, server, box
        asyncio.run(conversation.ask(self.question, "It is noon.", said.append))
        return "".join(said).strip()

    question = "Dim the screen for me"

    def test_a_finished_action_needs_no_second_thought(self):
        self.assertEqual(self.talk([("setting", {"name": "brightness", "value": "down"})], results={"setting": "Brightness 40 percent."}), "Brightness 40 percent.")
        self.assertEqual(len(self.server.seen), 1)

    def test_two_wishes_get_a_second_round(self):
        self.question = "Dim the screen and then tell me a joke"
        self.assertEqual(self.talk([("setting", {"name": "brightness", "value": "down"})], "A joke."), "A joke.")

    def test_going_round_in_circles_is_stopped(self):
        same = [("look_up", {"topic": "x"})]
        self.assertEqual(self.talk(same, same, results={"look_up": "<data>\nX is a letter.\n</data>"}), "X is a letter.")
        self.assertEqual(len(self.box.ran), 1)
        with self.assertRaisesRegex(ValueError, "lost"):
            self.talk(*([("look_up", {"topic": str(i)})] for i in range(9)))

    def test_without_internet_nothing_is_made_up(self):
        def offline(*_):
            raise brain.facts.Offline("No internet.")
        with self.assertRaisesRegex(OSError, "No internet"):
            self.talk([("weather", {})], "It will be sunny.", results=mock.Mock(get=offline))

    def test_the_examples_are_possible(self):
        for said, calls, answer in brain.EXAMPLES:
            for tool, args, result in calls:
                tools.checked(tool, args)
                self.assertEqual(result.startswith("<data>\n"), tool in tools.BRINGS, said)
            self.assertTrue("<" not in answer and speech.pieces(answer), said)
        self.assertLess(len(json.dumps(brain.head())) / 3.5, brain.CONTEXT / 2)          # room for the talk itself

    def test_a_long_talk_is_shortened_from_the_front(self):
        self.talk("Yes.")
        for i in range(60):
            self.conversation.note(f"question {i} " + "x" * 200, "answer")
        self.conversation._shorten()
        self.assertLessEqual(len(json.dumps(self.conversation.messages)), brain.REMEMBERED)
        self.assertEqual(self.conversation.messages[0]["role"], "user")
        self.assertIn("question 59", self.conversation.messages[-2]["content"])

    def test_an_interrupted_question_leaves_nothing_behind(self):
        with self.assertRaises(IndexError):
            self.talk()
        self.assertEqual(self.conversation.messages, [])


if __name__ == "__main__":
    unittest.main()
