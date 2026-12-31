"""What this very computer can do, measured: which encoders run, how long an export takes in every way beside an ordinary one, how fast a
film is decoded, and whether the speed holds when the computer is warm. Nothing is changed; the films are made here and thrown away."""
import glob
import os
import shutil
import subprocess
import tempfile
import threading
import time

from . import Trouble, judge
from .export import Export, Wish
from .film import Film
from .machine import card, threads
from .run import Progress, ffmpeg, on_stop

ORDINARY = ["-c:v", "libx264", "-preset", "medium", "-crf", "19", "-pix_fmt", "yuv420p", "-c:a", "copy"]    # as most programs export
FILMS = [("1080p60", "1920x1080", 60, "h264"), ("4K30", "3840x2160", 30, "h264")]


def say(line=""):
    print(line, flush=True)


def heard(*command):
    """The first lines a program says; empty if it is not there."""
    try:
        run = subprocess.run(command, capture_output=True, text=True, timeout=20, errors="replace", check=False)
        return [line.strip() for line in (run.stdout + run.stderr).splitlines() if line.strip()]
    except (OSError, subprocess.TimeoutExpired):
        return []


def one(path):
    try:
        with open(path, encoding="utf-8") as file:
            return file.read().strip()
    except OSError:
        return ""


def film(folder, name, size, rate, seconds):
    """Fine structure that moves, with the noise of a sensor: hard to encode, as a real film is."""
    path = os.path.join(folder, name + ".mp4")
    ffmpeg(["-f", "lavfi", "-i", f"mandelbrot=s={size}:r={rate}:start_scale=0.3:end_scale=0.05:end_pts=2000,noise=c0s=6:allf=t,format=yuv420p,setparams=range=tv:color_primaries=bt709:color_trc=bt709:colorspace=bt709",
            "-f", "lavfi", "-i", "sine=f=440:r=48000", "-t", seconds, "-c:v", "libx264", "-preset", "ultrafast", "-crf", "14", "-g", rate, "-c:a", "aac", path], folder)
    return Film(path)


class Watch:
    """The clock of the processor and its warmth, once in a second."""
    def __init__(self):
        self.warm = next((os.path.dirname(p) + "/temp1_input" for p in glob.glob("/sys/class/hwmon/hwmon*/name") if one(p) == "coretemp"), "")
        self.seen, self.on = [], True
        self.held = self.throttled()
        threading.Thread(target=self.look, daemon=True).start()

    @staticmethod
    def throttled():
        return sum(int(one(p) or 0) for p in glob.glob("/sys/devices/system/cpu/cpu*/thermal_throttle/core_throttle_count"))

    def look(self):
        while self.on:
            clocks = [int(c) / 1e3 for c in map(one, glob.glob("/sys/devices/system/cpu/cpu*/cpufreq/scaling_cur_freq")) if c]
            self.seen.append((sum(clocks) / len(clocks) if clocks else 0, int(one(self.warm) or 0) / 1000 if self.warm else 0))
            time.sleep(1)

    def end(self):
        self.on = False
        half = self.seen[len(self.seen) // 2:] or [(0, 0)]
        return f"{sum(c for c, _ in half) / len(half):.0f} MHz, {max(t for _, t in self.seen or [(0, 0)]):.0f} °C, held back {self.throttled() - self.held} times"


def machine():
    say("Processor:  " + next((line.split(":")[1].strip() for line in one("/proc/cpuinfo").splitlines() if line.startswith("model name")), "?") + f", {threads()} threads")
    say("Profile:    " + (" ".join(heard("powerprofilesctl", "get")[:1]) or "?") + ", " + (one("/sys/devices/system/cpu/cpu0/cpufreq/energy_performance_preference") or "no preference"))
    say("Graphics:   " + (card() or "no Intel graphics processor"))
    drivers = [line for line in heard("vainfo") if "Driver version" in line or "VAEntrypointEnc" in line or "VAEntrypointVLD" in line]
    for line in drivers[:1] + sorted({" ".join(line.split()) for line in drivers[1:]}):
        say("            " + line)
    say("Vulkan:     " + (next((line.split("=")[1].strip() for line in heard("vulkaninfo", "--summary") if line.startswith("deviceName")), "") or "?"))
    say("OpenCL:     " + (next((line.split("Device Name")[1].strip() for line in heard("clinfo") if "Device Name" in line), "") or "none"))


def row(name, spent, made, v, score):
    say(f"  {name:44} {spent:7.1f} s  {float(v.length) / spent:6.2f}× as fast as it plays  {os.path.getsize(made) / 1e6:7.1f} MB  VMAF {score.vmaf:5.1f}, worst {score.worst:5.1f}")


def exports(source, folder):
    """An ordinary export and all of ours. The score of each is measured in the same places of the film."""
    v, begin = source.video, time.monotonic()
    ordinary = os.path.join(folder, "ordinary.mkv")
    ffmpeg(["-i", source.path, *ORDINARY, ordinary], folder)
    spent = time.monotonic() - begin
    probe = Export(source, "x.mkv", Wish(depth=8), folder, Progress(1, False))
    row("ordinary: x264 medium, CRF 19", spent, ordinary, v, probe.prove(ordinary, Film(ordinary).packets())[0])
    for quality in ("high", "best"):
        for codec in ("h264", "hevc"):
            for by in (("gpu", "cpu") if card() else ("cpu",)):
                name = f"{quality}-{codec}-{by}.mp4"
                work = Export(source, name, Wish(quality, codec, by=by, copy=False), folder, Progress(source.length, False))
                work.quick = False
                try:
                    work.run(name)
                except Trouble as why:
                    say(f"  dynos-render {quality} {codec} {by}: {why}")
                    continue
                made = os.path.join(folder, name)
                proof = work.log["proof"]
                row(f"dynos-render {quality}: {work.log['way']}", work.log["all"], made, v, judge.Score([(proof["vmaf"], proof["colour"])]))
                say(f"  {'':44} of that {work.log['seconds']:.1f} s encoding; value {work.log['value']}; its worst place {proof['worst']}")
                os.remove(made)


def decoding(source, folder):
    ways = [("the processor", [])] + ([("VA-API", ["-hwaccel", "vaapi", "-hwaccel_device", card(), "-hwaccel_output_format", "vaapi"])] if card() else [])
    for name, how in ways:
        try:
            spent, frames = ffmpeg([*how, "-i", source.path, "-an", "-f", "null", "-"], folder)
            say(f"  decoded by {name}: {frames / spent:.0f} pictures in a second")
        except Trouble as why:
            say(f"  decoded by {name}: {why}")


def lasting(source, folder, seconds):
    """The same work again and again: is it as fast at the end as at the beginning?"""
    for by in (("gpu", "cpu") if card() else ("cpu",)):
        work = Export(source, "x.mkv", Wish("high", "h264", by=by, copy=False), folder, Progress(1, False))
        work.quick = False
        try:
            found = next(work.candidates(), None)
        except Trouble as why:
            say(f"  {by}: {why}")
            continue
        if not found:
            continue
        watch, turns, begin = Watch(), [], time.monotonic()
        while time.monotonic() - begin < seconds:
            spent, frames = work.whole(found["way"], found["value"], "again.mkv")
            turns.append(frames / spent)
        say(f"  {found['way'].says()}: {turns[0]:.0f} pictures in a second at first, {turns[-1]:.0f} after {time.monotonic() - begin:.0f} s; {watch.end()}")


def measure(asked):
    if shutil.which("ffmpeg") is None:
        raise Trouble("ffmpeg is not installed.")
    folder = tempfile.mkdtemp(prefix="dynos-measure-", dir=os.path.expanduser("~/.cache") if os.path.isdir(os.path.expanduser("~/.cache")) else None)
    on_stop(folder)
    try:
        machine()
        sources = [("Your film", Film(asked.names[0]))] if asked.names else [(name, film(folder, name, size, rate, 12)) for name, size, rate, _ in FILMS]
        for name, source in sources:
            say(f"\n{name}: {source.video.wide} × {source.video.high}, {float(source.video.rate):.0f} pictures in a second, {source.length:.0f} s")
            decoding(source, folder)
            exports(source, folder)
        seconds = int(os.environ.get("DYNOS_RENDER_LASTING", "180"))
        say(f"\n{seconds} seconds without a pause:")
        lasting(sources[0][1], folder, seconds)
        return 0
    finally:
        shutil.rmtree(folder, ignore_errors=True)

