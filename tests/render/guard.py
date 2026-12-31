#!/usr/bin/env python3
"""Exports films of every kind with dynos-render and measures what comes out with ffmpeg alone, not with the program's own eyes. It fails
when an export is worse than asked, has a picture too few or too many, says its colours wrongly, or has its sound more than 10 ms off.
    guard.py FOLDER [CASE...]"""
import array
import json
import os
import signal
import subprocess
import sys
import time

import films

HERE = os.path.dirname(os.path.abspath(__file__))
PROGRAM = os.environ.get("DYNOS_RENDER", "/usr/local/bin/dynos-render")
FOLDER, failed, CASES = "", [], {}
HIGH, BEST = 95.0, 96.8


def case(run):
    CASES[run.__name__] = run
    return run


def ok(name, good, what):
    print(f"{'OK    ' if good else 'FAILED'} {name}: {what}", flush=True)
    if not good:
        failed.append(name)


def at(name):
    return os.path.join(FOLDER, name)


def probe(path, *what):
    return json.loads(subprocess.run(["ffprobe", "-v", "error", "-of", "json", *what, path], capture_output=True, text=True, check=True).stdout)


def video(path):
    return next(s for s in probe(path, "-show_streams")["streams"] if s["codec_type"] == "video")


def times(path):
    """When each picture is shown."""
    return sorted(float(p["pts_time"]) for p in probe(path, "-select_streams", "v:0", "-show_entries", "packet=pts_time,flags")["packets"] if "D" not in p["flags"])


def pictures(path):
    """How many there really are, decoded."""
    return int(probe(path, "-count_frames", "-select_streams", "v:0", "-show_entries", "stream=nb_read_frames")["streams"][0]["nb_read_frames"])


def render(*words, around=None, code=0):
    """Runs the program: its report and the seconds it took."""
    out = words[-1]
    if os.path.exists(out):
        os.remove(out)
    report = at("report.json")
    dashes = words.index("--") if "--" in words else len(words)
    begin = time.monotonic()
    run = subprocess.run([sys.executable, PROGRAM, "--report", report, *map(str, words[:dashes]), *map(str, words[dashes:])], capture_output=True, text=True, env=dict(os.environ, **(around or {})), check=False)
    spent = time.monotonic() - begin
    left = [f for f in os.listdir(os.path.dirname(out)) if f.startswith(".dynos-render-")]
    if run.returncode != code or left:
        print(run.stdout[-1500:], run.stderr[-3000:], left)
        raise RuntimeError(f"it ended with {run.returncode}: {(run.stderr.strip().splitlines() or [''])[-1]}")
    if code:
        return run.stderr, spent
    with open(report, encoding="utf-8") as file:
        return json.load(file), spent


def vmaf(made, film, change="null", depth=8, step=3, first=None):
    """The whole export against the whole film, brought to the shape of the export by `change`. (VMAF, PSNR of the worse colour plane)"""
    form = "yuv420p10le" if depth > 8 else "yuv420p"
    line = f"settb=1/1000,setpts=N,format={form}"
    high = min(video(made)["width"], video(made)["height"])
    big = "scale=-2:1080:flags=bicubic," if high < 1000 else ""
    model = "vmaf_4k_v0.6.1" if high >= 1600 else "vmaf_v0.6.1"
    log = at("vmaf.json")
    films.ffmpeg("-i", made, *(first or []), "-i", film, "-lavfi", f"[0:v]{big}{line}[a];[1:v]{change},{big}{line}[b];[a][b]libvmaf=model=version={model}:feature=name=psnr:n_threads=4:n_subsample={step}:log_fmt=json:log_path={log}",
                 "-fps_mode", "passthrough", "-enc_time_base:v", "filter", "-f", "null", "-")
    with open(log, encoding="utf-8") as file:
        mean = json.load(file)["pooled_metrics"]
    return mean["vmaf"]["mean"], min(mean["psnr_cb"]["mean"], mean["psnr_cr"]["mean"])


def bands(path):
    """How visible steps are where colours should flow into each other (CAMBI, which VMAF does not see): from about 5 they catch the eye."""
    films.ffmpeg("-i", path, "-i", path, "-lavfi", f"[0:v][1:v]libvmaf=feature=name=cambi:n_threads=4:n_subsample=10:log_fmt=json:log_path={at('bands.json')}", "-f", "null", "-")
    with open(at("bands.json"), encoding="utf-8") as file:
        return json.load(file)["pooled_metrics"]["cambi"]["mean"]


def smoothly(name, made, film):
    now, was = bands(made), bands(film)
    ok(name, now < max(5, was + 2), f"steps in smooth colours {now:.2f}, in the film {was:.2f}")


def sync(path):
    """The time from the first flash of each second to its beep."""
    said = subprocess.run(["ffmpeg", "-v", "error", "-noautorotate", "-i", path, "-vf", "crop=iw/20:ih/12:iw/200:ih/200,format=gray,signalstats,metadata=print:key=lavfi.signalstats.YAVG:file=-", "-an", "-fps_mode", "passthrough", "-f", "null", "-"], capture_output=True, text=True, check=True).stdout
    flashes, now, bright = [], 0.0, False
    for line in said.splitlines():
        if "pts_time:" in line:
            now = float(line.split("pts_time:")[1].split()[0])
        elif "YAVG=" in line:
            light = float(line.split("=")[1]) > 128
            if light and not bright:
                flashes.append(now)
            bright = light
    sound = array.array("h", subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-vn", "-map", "0:a:0", "-ac", "1", "-ar", "48000", "-af", "aresample=async=1:first_pts=0", "-f", "s16le", "-"], capture_output=True, check=True).stdout)
    beeps, quiet = [], 48000
    for i, value in enumerate(sound):
        if abs(value) > 4000:
            if quiet > 4800:
                beeps.append(i / 48000)
            quiet = 0
        else:
            quiet += 1
    pairs = [(f, min(beeps, key=lambda b: abs(b - f))) for f in flashes] if beeps else []
    return [b - f for f, b in pairs]


def judge(name, made, film, log, least, change="null", depth=8, colour=33.0, frames=None, tags=("tv", "bt709", "bt709", "bt709"), sound=True, itself=None, first=None):
    """All that must be right in an export of the whole film."""
    v = video(made)
    want = len(times(film)) if frames is None else frames
    ok(name, pictures(made) == want == len(times(made)), f"{pictures(made)} pictures of {want}")
    said = tuple(v.get(k) for k in ("color_range", "color_space", "color_primaries", "color_transfer"))
    ok(name, said == tags, f"colours are said as {said}")
    score, planes = vmaf(made, film, change, depth, first=first)
    if itself is None and score < least:                        # pictures that stand still get 97.4 for themselves
        itself = vmaf(film, film, change, depth)[0] if change == "null" and not first else 100
    least = min(least, (itself or 100) - 2)
    ok(name, score >= least and planes >= colour, f"VMAF {score:.2f} of at least {least:.2f}, colour planes {planes:.1f} dB; {log['way']}, value {log.get('value')}")
    if sound:
        was, now = sync(film), sync(made)
        off = [abs(a - b) for a, b in zip(was, now)]
        ok(name, len(was) == len(now) and len(was) > 1 and max(off) <= 0.010, f"sound at most {max(off or [9]) * 1000:.1f} ms from where it was, at {len(now)} of {len(was)} places")


# ---- the films ------------------------------------------------------------------------------------------------------------------

@case
def grain():
    film = films.make("grain", at("grain.mp4"), seconds=8, rate=30)
    log, spent = render("--encode", film, at("grain-high.mp4"))
    judge("grain", at("grain-high.mp4"), film, log, HIGH)
    smoothly("grain", at("grain-high.mp4"), film)
    log, spent = render("--encode", film, at("grain-again.mp4"))
    judge("grain, again", at("grain-again.mp4"), film, log, HIGH)
    ok("grain, again", "samples" not in log, f"it began with what the last film needed; {log['all']} s, of that {log['seconds']} s encoding")
    film = films.make("motion", at("motion30.mp4"), seconds=8, rate=30)
    log, spent = render("--encode", film, at("motion30-high.mp4"))
    judge("another film after it", at("motion30-high.mp4"), film, log, HIGH)
    ok("grain", log["way"].startswith("H.264"), f"{log['all']} s, of that {log['seconds']} s encoding ({spent:.1f} s with everything)")


@case
def motion():
    film = films.make("motion", at("motion.mp4"), seconds=14, rate=60)
    log, _ = render("--encode", "--quality", "best", film, at("motion-best.mp4"))
    judge("motion, best", at("motion-best.mp4"), film, log, BEST)
    log, _ = render("--codec", "hevc", film, at("motion-hevc.mp4"))
    judge("motion, HEVC", at("motion-hevc.mp4"), film, log, HIGH)
    ok("motion, HEVC", video(at("motion-hevc.mp4"))["codec_tag_string"] == "hvc1", "players of Apple know it")


@case
def text():
    film = films.make("text", at("text.mp4"), seconds=8, rate=30)
    log, _ = render("--encode", film, at("text-high.mkv"))
    judge("text", at("text-high.mkv"), film, log, HIGH)
    film = films.parts(at("parts.mp4"), 11)                     # the samples meet each of the three, the hardest place is in one of them
    log, _ = render("--encode", film, at("parts-high.mp4"), around={"XDG_CACHE_HOME": at("cache-parts")})
    judge("three kinds in one film", at("parts-high.mp4"), film, log, HIGH, sound=False)
    ok("three kinds in one film", len(log["tried"]) == 0, f"encoded once; {log['times']} {log['tried']}")


@case
def gradient():
    film = films.make("gradient", at("gradient.mp4"), seconds=6, rate=30, bits=10, codec="hevc")
    log, _ = render("--encode", film, at("gradient-high.mp4"))
    judge("gradient, 10 bits", at("gradient-high.mp4"), film, log, HIGH, depth=10)
    ok("gradient, 10 bits", video(at("gradient-high.mp4"))["pix_fmt"] == "yuv420p10le", "it still has 10 bits")
    film = films.make("gradient", at("gradient8.mp4"), seconds=6, rate=30)
    log, _ = render("--encode", film, at("gradient8-high.mp4"))
    judge("gradient", at("gradient8-high.mp4"), film, log, HIGH)
    smoothly("gradient", at("gradient8-high.mp4"), film)


@case
def hdr():
    film = films.make("motion", at("hdr.mp4"), size="1920x1080", seconds=5, rate=30, bits=10, codec="hevc", hdr=True)
    for codec in ("hevc", "av1"):
        out = at(f"hdr-{codec}.mp4")
        log, _ = render("--encode", "--codec", codec, film, out)
        judge(f"HDR, {codec}", out, film, log, HIGH, depth=10, tags=("tv", "bt2020nc", "bt2020", "smpte2084"))
        side = [s["side_data_type"] for s in probe(out, "-select_streams", "v:0", "-show_entries", "frame_side_data", "-read_intervals", "%+#1").get("frames", [{}])[0].get("side_data_list", [])]
        ok(f"HDR, {codec}", any("Mastering" in s for s in side) and any("light" in s for s in side), f"it says how bright it was made: {side}")
    log, _ = render("--codec", "h264", film, at("hdr-sdr.mp4"))
    v = video(at("hdr-sdr.mp4"))
    ok("HDR to SDR", (v["pix_fmt"], v.get("color_transfer"), v.get("color_primaries")) == ("yuv420p", "bt709", "bt709") and pictures(at("hdr-sdr.mp4")) == len(times(film)), f"{v['pix_fmt']} {v.get('color_transfer')}; {log['way']}, VMAF {log['proof']['vmaf']} against its own picture for SDR")


@case
def smaller():
    film = films.make("grain", at("large.mp4"), size="3840x2160", seconds=5, rate=30)
    log, _ = render("--height", 1080, film, at("smaller.mp4"))
    judge("4K to 1080", at("smaller.mp4"), film, log, HIGH, change="scale=1920:1080:flags=lanczos+accurate_rnd+full_chroma_int")
    log, _ = render(film, at("large-high.mp4"))
    judge("4K", at("large-high.mp4"), film, log, HIGH)


@case
def web():
    film = films.make("grain", at("grain.mp4"), seconds=8, rate=30)
    log, _ = render(film, at("grain.webm"))
    judge("WebM", at("grain.webm"), film, log, HIGH)
    log, _ = render("--codec", "av1", film, at("grain-av1.mp4"))
    judge("AV1", at("grain-av1.mp4"), film, log, HIGH)


def hashes(path, *more):
    return subprocess.run(["ffmpeg", "-v", "error", "-noautorotate", *more, "-i", path, "-map", "0:v:0", "-fps_mode", "passthrough", "-f", "framehash", "-"], capture_output=True, text=True, check=True).stdout.splitlines()


@case
def copied():
    film = films.make("grain", at("grain.mp4"), seconds=8, rate=30)
    pure = [line.split(",")[-1] for line in hashes(film) if not line.startswith("#")]
    for name, how in (("grain.mov", []), ("grain-copy.mkv", [])):
        log, spent = render(*how, film, at(name))
        same = [line.split(",")[-1] for line in hashes(at(name)) if not line.startswith("#")] == pure
        ok("another container", same and "copied" in log["way"], f"{name}: every picture is the same, in {spent:.1f} s")
        off = [abs(a - b) for a, b in zip(sync(film), sync(at(name)))]
        ok("another container", off and max(off) <= 0.010, f"sound {max(off) * 1000:.1f} ms off")
    log, spent = render("--from", 2, "--to", 5, film, at("cut.mp4"))
    same = [line.split(",")[-1] for line in hashes(at("cut.mp4")) if not line.startswith("#")]
    ok("cut at key frames", "copied" in log["way"] and same == pure[60:150], f"{len(same)} pictures, the same as in the film, in {spent:.1f} s; {log['way']} {log['tried']}")
    off = [abs(a) for a in sync(at("cut.mp4"))]
    ok("cut at key frames", len(off) == 3 and max(off) <= 0.012 + abs(sync(film)[0]), f"sound {max(off or [9]) * 1000:.1f} ms off at {len(off)} places")
    log, _ = render("--from", 2.5, "--to", 5.3, film, at("cut2.mp4"))
    judge("cut anywhere", at("cut2.mp4"), film, log, HIGH, frames=84, sound=False, first=["-ss", "2.4995", "-t", "2.8"])
    off = [abs(a) for a in sync(at("cut2.mp4"))]
    ok("cut anywhere", len(off) == 3 and max(off) <= 0.012 + abs(sync(film)[0]), f"sound {max(off or [9]) * 1000:.1f} ms off")


@case
def uneven():
    """A recording of a screen: pictures come when something changes."""
    film = at("uneven.mp4")
    films.ffmpeg("-f", "lavfi", "-i", "testsrc2=s=1280x720:r=60:d=8,select='not(mod(n\\,7))+not(mod(n\\,5))+lt(mod(t\\,3)\\,1)',format=yuv420p,setparams=range=tv:color_primaries=bt709:color_trc=bt709:colorspace=bt709",
                 "-fps_mode", "vfr", "-enc_time_base:v", "filter", "-c:v", "libx264", "-crf", "12", film)
    for codec in ("h264", "hevc"):
        out = at(f"uneven-{codec}.mp4")
        log, _ = render("--encode", "--codec", codec, film, out)
        was, now = times(film), times(out)
        ok(f"uneven pace, {codec}", len(was) == len(now) and max(abs((a - was[0]) - (b - now[0])) for a, b in zip(was, now)) < 0.0015, f"{len(now)} pictures of {len(was)}, each at its time; VMAF {log['proof']['vmaf']}")


@case
def turned():
    """A film of a phone that was held upright."""
    flat, film = films.make("motion", at("flat.mp4"), seconds=13, rate=30), at("turned.mp4")
    films.ffmpeg("-display_rotation:v:0", "90", "-i", flat, "-c", "copy", film)
    turn = lambda path: next((int(s["rotation"]) for s in video(path).get("side_data_list", []) if "rotation" in s), 0)
    for codec in ("h264", "hevc"):
        out = at(f"turned-{codec}.mp4")
        log, _ = render("--encode", "--codec", codec, film, out)
        ok(f"turned, {codec}", turn(out) == turn(film) == 90 and (video(out)["width"], video(out)["height"]) == (1920, 1080), f"it says {turn(out)}° as the film does; {log['way']}, VMAF {log['proof']['vmaf']}")
        judge(f"turned, {codec}", out, film, log, HIGH)
    log, _ = render(film, at("turned.webm"))
    v = video(at("turned.webm"))
    ok("turned, WebM", (v["width"], v["height"]) == (1080, 1920) and turn(at("turned.webm")) == 0, f"the picture itself is turned: {v['width']} × {v['height']}")
    judge("turned, WebM", at("turned.webm"), film, log, HIGH, sound=False)


@case
def odd():
    """What cameras, old films and screens write."""
    full = at("full.mp4")
    films.ffmpeg("-f", "lavfi", "-i", "mandelbrot=s=1280x720:r=30,scale=out_range=pc:out_color_matrix=bt709,format=yuvj420p,setparams=range=pc:color_primaries=bt709:color_trc=bt709:colorspace=bt709", "-t", 5, "-c:v", "libx264", "-crf", 12, full)
    log, _ = render("--encode", full, at("full-high.mp4"))
    judge("full range", at("full-high.mp4"), full, log, HIGH, tags=("pc", "bt709", "bt709", "bt709"), sound=False)
    old = at("old.mp4")
    films.ffmpeg("-f", "lavfi", "-i", "mandelbrot=s=720x576:r=25,scale=out_color_matrix=bt601,format=yuv420p,setparams=range=tv:color_primaries=bt470bg:color_trc=bt470bg:colorspace=bt470bg", "-t", 5, "-c:v", "libx264", "-crf", 12, old)
    log, _ = render("--encode", old, at("old-high.mp4"))
    said = video(at("old-high.mp4")).get("color_space")
    ok("old television", said == "bt470bg" and log["proof"]["vmaf"] >= 93, f"its matrix is {said}; VMAF {log['proof']['vmaf']}")
    bare = at("bare.mkv")
    films.ffmpeg("-f", "lavfi", "-i", "mandelbrot=s=1279x719:r=30,format=bgr0", "-t", 4, "-c:v", "ffv1", "-pix_fmt", "bgr0", bare)
    log, _ = render(bare, at("bare.mp4"))
    judge("a screen of 1279 × 719 in RGB", at("bare.mp4"), bare, log, HIGH, change="crop=1278:718:0:0,scale=flags=lanczos+accurate_rnd+full_chroma_int:out_color_matrix=bt709:out_range=tv", sound=False, frames=120)
    later = at("later.mp4")
    films.ffmpeg("-i", films.make("grain", at("grain.mp4"), seconds=8, rate=30), "-itsoffset", 0.5, "-i", at("grain.mp4"), "-map", "0:v", "-map", "1:a", "-t", 6, "-c:v", "libx264", "-preset", "ultrafast", "-crf", 14, "-c:a", "aac", later)
    log, _ = render(later, at("later-high.mp4"))
    was, now = sync(later), sync(at("later-high.mp4"))
    ok("sound that begins later", len(was) == len(now) and max(abs(a - b) for a, b in zip(was, now)) <= 0.010, f"{now[0] * 1000:.0f} ms after the picture as before ({was[0] * 1000:.0f} ms)")
    short = at("short.mp4")
    films.ffmpeg("-i", at("grain.mp4"), "-t", 0.5, "-c:v", "libx264", "-preset", "ultrafast", "-c:a", "aac", short)
    log, _ = render("--encode", short, at("short-high.mp4"))
    ok("half a second", pictures(at("short-high.mp4")) == pictures(short), f"{pictures(short)} pictures; {log['all']} s")
    for seconds in (1.2, 2.1, 3):                               # measured as a whole, or by samples that fill nearly all of it
        films.ffmpeg("-i", at("grain.mp4"), "-t", seconds, "-c:v", "libx264", "-preset", "ultrafast", "-c:a", "aac", short)
        log, _ = render("--encode", short, at("short-high.mp4"), around={"XDG_CACHE_HOME": at(f"cache-{seconds}")})
        judge(f"{seconds} seconds", at("short-high.mp4"), short, log, HIGH, sound=False)


@case
def sized():
    film = films.make("grain", at("grain.mp4"), seconds=8, rate=30)
    log, _ = render("--size", 6, film, at("sized.mp4"))
    size = os.path.getsize(at("sized.mp4")) / 1e6
    ok("as large as asked", 5 <= size <= 6.05, f"{size:.2f} MB of 6; VMAF {log['proof']['vmaf']}")


@case
def composed():
    """What an app composes: two films with a fade, a picture on top, and its sound."""
    a, b = films.make("grain", at("grain.mp4"), seconds=8, rate=30), films.make("motion", at("flat.mp4"), seconds=13, rate=30)
    films.ffmpeg("-f", "lavfi", "-i", "color=red@0.6:s=400x200,format=rgba", "-frames:v", 1, at("title.png"))
    graph = ("[0:v:0]trim=0:5,setpts=PTS-STARTPTS,fade=out:st=4.5:d=0.5[a];[1:v:0]trim=1:9,setpts=PTS-STARTPTS,hue=s=0.8[b];[a][b]concat=n=2:v=1[c];[c][2:v]overlay=100:100[v];"
             "[0:a:0]atrim=0:5,asetpts=PTS-STARTPTS[x];[1:a:0]atrim=1:9,asetpts=PTS-STARTPTS[y];[x][y]concat=n=2:v=0:a=1[s]")
    inputs = ["-protocol_whitelist", "file,pipe", "-i", "file:grain.mp4", "-i", "flat.mp4", "-i", "title.png"]
    here = os.getcwd()
    os.chdir(FOLDER)                                            # names in the arguments mean files from where the app stands
    try:
        for ending in ("mp4", "webm"):
            log, _ = render("--length", 13, "--", *inputs, "-filter_complex", graph, "-map", "[v]", "-map", "[s]", "-c:a", "aac" if ending == "mp4" else "libopus", at("composed." + ending))
            films.ffmpeg(*inputs, "-filter_complex", graph, "-map", "[v]", "-map", "[s]", "-c:v", "libx264", "-preset", "ultrafast", "-qp", 0, "-pix_fmt", "yuv420p", "-c:a", "flac", at("pure.mkv"))
            judge(f"composed by an app, {ending}", at("composed." + ending), at("pure.mkv"), log, HIGH, frames=390)
    finally:
        os.chdir(here)
    ok("composed by an app", os.path.exists(a) and os.path.exists(b), "the films are still there")


@case
def tools():
    """What is not an export: the measurements for a computer, the comparison of two files, other work behind."""
    film = films.make("motion", at("flat.mp4"), seconds=13, rate=30)
    run = lambda *words, **more: subprocess.run([sys.executable, PROGRAM, *words], capture_output=True, text=True, env=dict(os.environ, **more), check=False)
    said = run("--measure", film, DYNOS_RENDER_LASTING="5")
    ok("--measure", said.returncode == 0 and all(w in said.stdout for w in ("ordinary: x264", "dynos-render high: H.264", "dynos-render best: HEVC", "pictures in a second at first")), said.stdout + said.stderr[-1500:])
    films.ffmpeg("-i", film, "-c:v", "libx264", "-preset", "ultrafast", "-crf", 40, "-c:a", "copy", at("poor.mp4"))
    said = run("--check", film, at("poor.mp4"))
    ok("--check", said.returncode == 1 and json.loads(said.stdout)["vmaf"] < 90 and json.loads(said.stdout)["pictures"] == [390, 390], f"{said.returncode}: {said.stdout.strip()} {said.stderr[-600:]}")
    said = run("--background", "sh", "-c", "chrt -p $$; echo done; exit 7")
    ok("--background", said.returncode == 7 and "SCHED_IDLE" in said.stdout and "done" in said.stdout, f"{said.returncode}: {said.stdout.split()} {said.stderr[-600:]}")


@case
def advised():
    """An app that writes its pictures to ffmpeg itself asks for the arguments first."""
    film = films.make("motion", at("flat.mp4"), seconds=13, rate=30)
    films.ffmpeg("-ss", 5, "-t", 2, "-i", film, "-an", "-c:v", "libx264", "-preset", "ultrafast", "-qp", 0, at("sample.mkv"))
    run = subprocess.run([sys.executable, PROGRAM, "--advise", at("sample.mkv")], capture_output=True, text=True, check=False)
    said = json.loads(run.stdout or "{}")
    ok("advice for an app", run.returncode == 0 and said.get("vmaf", 0) >= HIGH, f"{said or run.stderr[-300:]}")
    films.ffmpeg(*said["before"], "-i", film, "-vf", said["filter"], *said["encoder"], "-c:a", "copy", at("advised.mp4"))
    judge("advice for an app", at("advised.mp4"), film, {"way": said["way"]}, HIGH - 2)


@case
def stand_in():
    film = films.make("grain", at("large.mp4"), size="3840x2160", seconds=5, rate=30)
    log, spent = render("--proxy", film, at("proxy.mp4"))
    keys = sum("K" in p["flags"] for p in probe(at("proxy.mp4"), "-select_streams", "v:0", "-show_entries", "packet=flags")["packets"])
    ok("a stand-in for editing", keys == pictures(film) and video(at("proxy.mp4"))["height"] == 540, f"{keys} pictures, each by itself, {os.path.getsize(at('proxy.mp4')) / 1e6:.1f} MB, in {spent:.1f} s")


@case
def stopped():
    film = films.make("grain", at("large.mp4"), size="3840x2160", seconds=5, rate=30)
    run = subprocess.Popen([sys.executable, PROGRAM, "--encode", "--quality", "best", "--progress", film, at("stopped.mp4")], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
    seen = []
    for line in run.stdout:
        seen.append(line)
        if line.startswith("stage=Encoding") or len(seen) > 400:
            break
    run.send_signal(signal.SIGTERM)
    run.wait(10)
    time.sleep(0.5)
    left = [f for f in os.listdir(FOLDER) if f.startswith(".dynos-render-")] + ([1] if os.path.exists(at("stopped.mp4")) else [])
    busy = subprocess.run(["pgrep", "-x", "ffmpeg"], capture_output=True, text=True, check=False).stdout.split()
    ok("stopped by its app", not left and not busy, f"nothing is left behind and nothing runs on ({len(seen)} lines of progress were heard)")
    said, _ = render(at("nothing.mp4"), at("none.mp4"), code=1)
    ok("a film that is not there", "no file" in said, said.strip())
    was = os.stat(film)
    for words in (["--replace", film, film], ["--replace", "--length", "2", "--", "-i", film, "-map", "0:v", film]):
        run = subprocess.run([sys.executable, PROGRAM, *words], capture_output=True, text=True, check=False)
        now = os.stat(film)
        ok("a film in its own place", run.returncode == 1 and (was.st_ino, was.st_size, was.st_mtime_ns) == (now.st_ino, now.st_size, now.st_mtime_ns), run.stderr.strip()[:120])
    with open(film, "rb") as file, open(at("broken.mp4"), "wb") as broken:
        broken.write(file.read(200000))
    said, _ = render(at("broken.mp4"), at("none.mp4"), code=1)
    ok("a broken film", bool(said.strip()) and not os.path.exists(at("none.mp4")), said.strip()[:120])


@case
def hardware():
    """The choice between the graphics processor and the processor, with a stand-in for the first."""
    film = films.make("motion", at("quick.mp4"), size="1280x720", seconds=8, rate=30)
    tools = at("fake")
    os.makedirs(tools, exist_ok=True)
    if not os.path.exists(tools + "/ffmpeg"):
        os.symlink(os.path.join(HERE, "fake.py"), tools + "/ffmpeg")
    want = {"works": "Quick Sync", "plain": "Quick Sync", "broken": "the processor", "blind": "the processor", "late": "the processor", "loses": "the processor", "hangs": "the processor"}
    for how, by in want.items():
        cache = at("cache-" + how)
        around = {"PATH": tools + ":" + os.environ["PATH"], "FAKE": how, "FAKE_LOG": at("fake.log"), "DYNOS_RENDER_CARD": "/dev/dri/renderD128", "XDG_CACHE_HOME": cache, "DYNOS_RENDER_PATIENCE": "8"}
        for codec in ("h264", "hevc") if how == "works" else ("h264",):
            out = at(f"quick-{how}-{codec}.mp4")
            log, spent = render("--codec", codec, "--encode", film, out, around=around)
            ok(f"graphics processor: {how}, {codec}", by in log["way"], f"{log['way']} in {spent:.1f} s; tried: {[t['way'] + ': ' + t['why'] for t in log['tried']]}")
            judge(f"graphics processor: {how}, {codec}", out, film, log, HIGH)
        if how == "broken":
            open(at("fake.log"), "w", encoding="utf-8").close()
            render("--encode", film, out, around=around)
            ok("graphics processor: broken", not os.path.getsize(at("fake.log")), "the second time it is not even tried")
    around["FAKE"], around["XDG_CACHE_HOME"] = "works", at("cache-size")
    log, _ = render("--height", 480, "--quality", "best", film, at("quick-small.mp4"), around=around)
    ok("graphics processor: smaller", any("Quick Sync" in c["way"] for c in log["costs"]), f"{log['way']}, of {[(c['way'], c['seconds'], c['bytes']) for c in log['costs']]}; VMAF {log['proof']['vmaf']}")


def main():
    global FOLDER
    FOLDER = os.path.abspath(sys.argv[1])
    os.makedirs(FOLDER, exist_ok=True)
    for name in sys.argv[2:] or CASES:
        begin = time.monotonic()
        try:
            CASES[name]()
        except (RuntimeError, subprocess.CalledProcessError, StopIteration, KeyError, IndexError, ValueError) as error:
            ok(name, False, f"{type(error).__name__}: {error}")
        print(f"       {name} took {time.monotonic() - begin:.0f} s", flush=True)
    print(f"{len(failed)} failed: {failed}" if failed else "All exports are as they should be.")
    sys.exit(bool(failed))


main()
