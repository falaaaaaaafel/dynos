"""Stand-ins for the engines, so that the service can be tested without sound, models or a desktop."""
import asyncio
import json
import os
import tempfile

HOME = tempfile.TemporaryDirectory()
for name in ("HOME", "XDG_CONFIG_HOME", "XDG_DATA_HOME", "XDG_STATE_HOME", "XDG_CACHE_HOME", "XDG_RUNTIME_DIR"):
    os.environ[name] = HOME.name
os.environ["XDG_DATA_DIRS"] = os.path.join(HOME.name, "share")

from dynio import daemon, tools  # noqa: E402  (after the folders are set)


class Ears:
    """Hears the next of `lines` as soon as sound arrives. A line of None is silence."""

    def __init__(self, *lines):
        self.lines, self.process, self.told = list(lines), None, []
        self.on_speech = self.on_text = self.on_fault = lambda *a: None

    def expect(self, names, language):
        self.expected = names, language

    async def start(self):
        self.process = self
        self.returncode = None

    async def stop(self):
        self.process = None

    def tell(self, kind, pcm=b""):
        self.told += [kind] if kind != "a" else []
        if kind == "s":                              # what it may be so far; the end does not take it away
            asyncio.get_running_loop().call_soon(self.on_text, (self.lines[0] if self.lines else "") or "", "en", False)
        elif kind == "a":
            self.on_speech(0.0 if self.lines and self.lines[0] is None else 0.9 if pcm[:1] == b"\1" else 0.0)
        elif kind == "e":
            line = self.lines.pop(0) if self.lines else None
            asyncio.get_running_loop().call_soon(self.on_text, line or "", "en", True)


class Mouth:
    def __init__(self):
        self.said, self.languages, self.started = [], [], 0

    async def start(self):
        self.started += 1

    async def stop(self):
        pass

    def say(self, text, voice, language="en"):
        self.said.append((voice, text))
        self.languages.append(language)
        found = asyncio.get_running_loop().create_future()
        found.set_result(b"\0\0" * 240)
        return found

    def hush(self):
        pass


class Server:
    """A language model that answers with what the test wrote down: text, or (tool, arguments)."""

    def __init__(self, *answers):
        self.answers, self.seen, self.stopped, self.process = list(answers), [], 0, None

    async def start(self, name, path):
        pass

    async def stop(self):
        self.stopped += 1

    async def chat(self, messages, on_text, most=400, hands=True):
        self.hands = hands
        self.seen.append([dict(m) for m in messages])
        answer = self.answers.pop(0)
        if isinstance(answer, str):
            for word in answer.split(" "):
                on_text(word + " ")
                await asyncio.sleep(0.005)
            return answer, []
        return "", [(f"call{i}", name, json.dumps(args)) for i, (name, args) in enumerate(answer)]


async def microphone(on_frame):
    """Half a second of speech, then silence."""
    count = 0
    while True:
        on_frame((b"\1\0" if count < 16 else b"\0\0") * 512)
        count += 1
        await asyncio.sleep(0.0005)


class Computer:
    """Records the commands instead of running them."""

    def __init__(self, **answers):
        self.ran, self.answers = [], answers

    async def run(self, *command, text=None, timeout=15, limit=0):
        self.ran.append(command)
        return self.answers.get(command[0].replace("-", "_"), "")


async def silent(pcm, on_level=lambda level: None):
    on_level(0.5)
    await asyncio.sleep(0)


class Service:
    """A daemon with fakes and one client: `async with Service(...) as s`."""

    def __init__(self, ears=(), brain=(), **answers):
        self.computer = Computer(**answers)
        self.ears, self.mouth, self.server = Ears(*ears), Mouth(), Server(*brain)
        self.path = os.path.join(HOME.name, "dynio.sock")

    async def __aenter__(self):
        self.daemon = daemon.Daemon(ears=self.ears, mouth=self.mouth, server=self.server, play=silent, listen=microphone, run=self.computer.run)
        self.daemon.tools.run = self.computer.run
        self.task = asyncio.ensure_future(self.daemon.serve(self.path))
        while not os.path.exists(self.path):
            await asyncio.sleep(0.01)
        self.reader, self.writer = await asyncio.open_unix_connection(self.path)
        return self

    async def __aexit__(self, *_):
        self.writer.close()
        self.task.cancel()
        await asyncio.gather(self.task, return_exceptions=True)

    def send(self, **message):
        self.writer.write(json.dumps(message).encode() + b"\n")

    async def until(self, event, **fits):
        """All events up to the first one of this kind with these values."""
        got = []
        while True:
            got.append(json.loads(await asyncio.wait_for(self.reader.readline(), 5)))
            if got[-1]["event"] == event and all(got[-1].get(k) == v for k, v in fits.items()):
                return got


__all__ = ["Service", "Computer", "tools", "HOME"]
