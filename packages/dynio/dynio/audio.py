"""Sound in and out through PipeWire, and the two processes that hear and speak.

Nothing here writes sound to a disk.
"""
import array
import asyncio
import base64
import json
import math
import os
import re
import struct
import sys

HEAR, SPEAK = 16000, 44100           # samples a second
FRAME = 512                          # 32 ms of the microphone
PICTURE = 1 / 30                     # how often the level is reported while speaking
QUIET, LOUD = -55.0, -12.0           # dB below full scale: a silent room and a raised voice


def loudness(pcm):
    """0 to 1 for 16-bit sound. Ears hear ratios, so the scale is even in decibels: 20 log10(rms)."""
    samples = array.array("h", pcm)
    if not samples:
        return 0.0
    power = sum(s * s for s in samples) / len(samples) / 32768 ** 2
    if power <= 0:
        return 0.0
    return min(1.0, max(0.0, (10 * math.log10(power) - QUIET) / (LOUD - QUIET)))


def chime(*notes, length=0.28, decay=16.0, volume=0.16):
    """A small struck bar: damped oscillators, x(t) = e^(-decay t) sin(2 pi f t), one after the other.
    A free bar rings at 1, 2.756 and 5.404 times its lowest tone, and the higher tones die first."""
    gap, count = 0.07, int(SPEAK * (length + 0.07 * (len(notes) - 1)))
    out = [0.0] * count
    for i, tone in enumerate(notes):
        start = int(i * gap * SPEAK)
        for ratio, share in ((1, 1.0), (2.756, 0.25), (5.404, 0.08)):
            for n in range(start, count):
                t = (n - start) / SPEAK
                out[n] += share * math.exp(-decay * ratio * t) * math.sin(2 * math.pi * tone * ratio * t)
    fade = SPEAK // 100
    return array.array("h", (int(32767 * volume * x * min(1, (count - n) / fade)) for n, x in enumerate(out))).tobytes()


class Child:
    """A helper process that is started when it is needed and stopped to give its memory back."""

    def __init__(self, *command):
        self.command, self.process, self.reader = command, None, None

    async def start(self):
        if self.process and self.process.returncode is None:
            return
        self.process = await asyncio.create_subprocess_exec(*self.command, stdin=asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE, limit=2 ** 25,
                                                            env={**os.environ, "PYTHONPATH": os.path.dirname(os.path.dirname(__file__))})
        self.reader = asyncio.ensure_future(self._read(self.process))

    async def _read(self, process):
        async for line in process.stdout:
            self.heard(json.loads(line))
        if self.process is process:                  # it ended by itself
            self.process = None
            self.ended()

    def send(self, data):
        if self.process and self.process.returncode is None:
            self.process.stdin.write(data)

    async def stop(self):
        process, self.process = self.process, None
        if process:
            if process.returncode is None:
                process.kill()
            await process.wait()
            await asyncio.wait([self.reader])
            self.ended()

    def heard(self, message):
        raise NotImplementedError

    def ended(self):
        """The process is gone, whether it was asked to go or not."""


class Ears(Child):
    """dynio-ears: speech or silence for each frame, and the words. on_speech and on_text are called with them."""

    def __init__(self, models, names, program="/usr/lib/dynio/dynio-ears"):
        super().__init__(program, models, names, "")
        self.on_speech = self.on_text = self.on_fault = lambda *a: None
        self.better = lambda first, second: first    # which of two (text, language) makes sense, when it could be either

    def expect(self, names, language):
        """Before it starts: words that may come up, and the language of the last time."""
        self.command = (*self.command[:2], names, language)

    def heard(self, message):
        if "speech" in message:
            self.on_speech(message["speech"])
        elif "text" in message:
            said = message["text"].strip(), message["language"]
            if message.get("or"):
                said = self.better(said, (message["or"].strip(), message["or_language"])) if said[0] else (message["or"].strip(), message["or_language"])
            # Whisper sometimes says the same thing over and over: once is enough.
            self.on_text(re.sub(r"(.{6,}?)\1{2,}", r"\1", said[0]), said[1], message["final"])
        elif "error" in message:
            self.on_fault(message["error"])

    async def stop(self):
        self.on_speech = self.on_text = self.on_fault = lambda *a: None      # asked to go: that is no fault
        await super().stop()

    def ended(self):
        self.on_fault("I stopped hearing. Please try again.")

    def tell(self, kind, pcm=b""):
        self.send(struct.pack("<cI", kind.encode(), len(pcm)) + pcm)


class Mouth(Child):
    """Turns sentences into sound, one at a time and in order."""

    def __init__(self, models):
        super().__init__(sys.executable, "-m", "dynio.mouth", models)
        self.waiting, self.busy = [], False

    def say(self, text, voice, language="en"):
        """A future with the sound."""
        found = asyncio.get_running_loop().create_future()
        if not self.process:                         # it fell over: be silent, not stuck
            found.set_result(b"")
            return found
        self.waiting.append((found, json.dumps({"say": text, "voice": voice, "language": language}).encode() + b"\n"))
        self._next()
        return found

    def _next(self):
        if self.waiting and not self.busy:
            self.busy = True
            self.send(self.waiting[0][1])

    def heard(self, message):
        self.busy = False
        if self.waiting and message["say"] == json.loads(self.waiting[0][1])["say"]:       # else it was dropped by hush()
            found, _ = self.waiting.pop(0)
            if not found.done():
                found.set_result(base64.b64decode(message["pcm"]))
        self._next()

    def hush(self):
        """Drops what has not been made yet."""
        for found, _ in self.waiting:
            if not found.done():
                found.set_result(b"")
        self.waiting.clear()

    def ended(self):
        self.busy = False
        self.hush()


async def listen(on_frame):
    """Hands every 32 ms of the microphone to on_frame until it is cancelled."""
    # pw-cat keeps 4 KB back when it writes to a pipe; stdbuf makes it hand over the sound at once.
    process = await asyncio.create_subprocess_exec("stdbuf", "-o0", "pw-cat", "--record", "--raw", "--rate", str(HEAR), "--channels", "1", "--format", "s16",
                                                   "--latency", "20ms", "--media-role", "Communication", "-", stdout=asyncio.subprocess.PIPE, stderr=asyncio.subprocess.DEVNULL)
    try:
        while True:
            on_frame(await process.stdout.readexactly(FRAME * 2))
    except asyncio.IncompleteReadError:
        raise OSError("I cannot hear anything: there is no microphone.") from None
    finally:
        if process.returncode is None:
            process.kill()


async def play(pcm, on_level=lambda level: None):
    """Plays 44.1 kHz sound and returns when it has been heard. on_level gets its loudness 30 times a second."""
    if not pcm:
        return
    process = await asyncio.create_subprocess_exec("pw-cat", "--playback", "--raw", "--rate", str(SPEAK), "--channels", "1", "--format", "s16",
                                                   "--latency", "40ms", "--media-role", "Communication", "-", stdin=asyncio.subprocess.PIPE, stderr=asyncio.subprocess.DEVNULL)
    try:
        process.stdin.write(pcm)
        process.stdin.write_eof()
        loop, step = asyncio.get_running_loop(), int(SPEAK * PICTURE) * 2
        start = loop.time()
        for i in range(0, len(pcm), step):
            on_level(loudness(pcm[i:i + step]))
            await asyncio.sleep(max(0, start + (i + step) / 2 / SPEAK - loop.time()))
        if await process.wait():
            raise OSError("I cannot speak: there is no loudspeaker.")
    finally:
        on_level(0.0)
        if process.returncode is None:
            process.kill()
