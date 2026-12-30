"""Runs ffmpeg: what it says about its progress, what went wrong, and an end for all of them when one fails or we are stopped."""
import os
import shutil
import signal
import subprocess
import sys
import threading
import time

from . import Trouble

QUIET = ["ffmpeg", "-hide_banner", "-nostdin", "-y", "-v", "error"]
_running = set()


class Progress:
    """How far the whole work is, in microseconds of the film, as ffmpeg itself would say it: programs that can read ffmpeg can
    read this. Parts of the work take their share of it: samples, the encoding, the check."""
    def __init__(self, length, say):
        self.length, self.say, self.done, self.share, self.part, self.last = max(length, 0.001), say, 0.0, 0.0, "", -1
        self.lock, self.terminal = threading.Lock(), sys.stderr.isatty()

    def begin(self, part, share):
        self.done = min(1.0, self.done + self.share)
        self.part, self.share = part, min(share, (1 - self.done) * 0.9)     # begun again in another way, the rest gets shorter steps
        self.tell(0)

    def tell(self, within):
        whole = min(1.0, self.done + self.share * min(1.0, max(0.0, within)))
        with self.lock:
            if whole <= self.last:
                return
            self.last = whole
            if self.say:
                print(f"out_time_us={int(whole * self.length * 1e6)}\nstage={self.part}\nprogress=continue", flush=True)
            elif self.terminal:
                print(f"\r\033[K{self.part} {whole * 100:3.0f} %", end="", file=sys.stderr, flush=True)

    def end(self):
        if self.say:
            print(f"out_time_us={int(self.length * 1e6)}\nprogress=end", flush=True)
        elif self.terminal:
            print("\r\033[K", end="", file=sys.stderr, flush=True)


class Work:
    """One ffmpeg. `heard` gets the seconds that are done; `frames` is how many pictures it wrote."""
    def __init__(self, arguments, folder, heard=None, **more):
        self.frames, self.heard, self.said, self.begin = 0, heard, [], time.monotonic()
        self.sign = self.begin                                  # of life: the last time it got on
        around = dict(os.environ, LC_ALL="C.UTF-8", SVT_LOG="1")
        self.process = subprocess.Popen([*QUIET, "-progress", "pipe:1", "-nostats", *map(str, arguments)], cwd=folder, env=around, stdin=subprocess.DEVNULL,
                                        stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, errors="replace", **more)
        _running.add(self.process)
        self.listeners = [threading.Thread(target=self._progress, daemon=True), threading.Thread(target=self._trouble, daemon=True)]
        for listener in self.listeners:
            listener.start()

    def _progress(self):
        for line in self.process.stdout:
            name, _, value = line.strip().partition("=")
            if name == "frame" and value.strip().isdigit():
                if int(value) != self.frames:
                    self.sign = time.monotonic()
                self.frames = int(value)
            elif name == "out_time_us" and self.heard and value.lstrip("-").isdigit():
                self.heard(max(0, int(value)) / 1e6)

    def _trouble(self):
        for line in self.process.stderr:
            if line.strip():
                self.said = [*self.said[-40:], line.strip()]

    def wait(self, patience=None):
        """The seconds it took. Trouble if it failed."""
        while True:                                             # a graphics processor that hangs is given up, the processor takes over
            try:
                code = self.process.wait(1 if patience else None)
                break
            except subprocess.TimeoutExpired:
                if time.monotonic() - self.sign > patience:
                    self.stop()
                    raise Trouble("It does not go on.") from None
        for listener in self.listeners:
            listener.join(5)
        _running.discard(self.process)
        if code:
            raise Trouble(next((s for s in reversed(self.said) if "Conversion failed" not in s and "Nothing was written" not in s), f"ffmpeg ended with {code}."))
        return time.monotonic() - self.begin

    def stop(self):
        if self.process.poll() is None:
            self.process.kill()
            self.process.wait()
        _running.discard(self.process)


def ffmpeg(arguments, folder, heard=None, patience=None):
    """Runs it to the end: the seconds it took, and the pictures it wrote. patience: seconds without a new picture."""
    work = Work(arguments, folder, heard)
    try:
        return work.wait(patience), work.frames
    finally:
        work.stop()


def side_by_side(jobs, folder, at_once, heard=None):
    """Runs several (list of (arguments, frames)) at the same time, the longest first. heard: pictures of all that are done."""
    left, busy, wrote = sorted(range(len(jobs)), key=lambda i: -jobs[i][1]), {}, {}
    try:
        while left or busy:
            while left and len(busy) < at_once:
                i = left.pop(0)
                busy[i] = Work(jobs[i][0], folder)
            for i, work in list(busy.items()):
                if work.process.poll() is not None:
                    work.wait()
                    wrote[i] = work.frames
                    del busy[i]
            if heard:
                heard(sum(wrote.values()) + sum(work.frames for work in busy.values()))
            time.sleep(0.05)
    finally:
        for work in busy.values():
            work.stop()
    return [wrote[i] for i in range(len(jobs))]


def on_stop(folder):
    """Stopped from outside: ends what runs and leaves nothing behind."""
    def leave(number, _):
        for process in list(_running):
            process.kill()
        shutil.rmtree(folder, ignore_errors=True)
        os._exit(128 + number)
    for number in (signal.SIGTERM, signal.SIGINT, signal.SIGHUP):
        signal.signal(number, leave)
