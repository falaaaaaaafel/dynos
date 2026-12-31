"""dynos-render: exports video as fast as this computer can, as good as asked, and measured.

    dynos-render FILM OUT                       H.264 that nobody can tell from the film at a normal distance ("high")
    dynos-render FILM OUT --quality best        … and not at a close look either
    dynos-render [HOW] --length 60 -- ARGUMENTS OUT
                                                for apps: the arguments of ffmpeg, the picture as the first -map, nothing about
                                                its encoder
    dynos-render --advise SAMPLE                for apps that write the pictures of their export to ffmpeg themselves: the arguments of
                                                the fastest encoder that is good enough for this sample, as JSON
    dynos-render --proxy FILM OUT               a small stand-in for editing
    dynos-render --check FILM EXPORT            how near an export is to its film
    dynos-render --measure [FILM]               what this computer can do
    dynos-render --background COMMAND…          any other long work, behind everything else

It looks for the fastest encoder that works here (Quick Sync, then the processor), tries it on samples of the film, corrects it until
VMAF says that they are as good as asked, encodes, and measures the finished file. What needs no encoding is copied. A render never
takes the computer from who sits in front of it: see render.slice."""
import argparse
import json
import os
import shutil
import sys
import tempfile
import time

from . import Trouble, judge
from .film import HOLDS, Film
from .machine import go_behind
from .run import Progress, on_stop
from .ways import NAMES

QUALITIES = "small, good, high, best or a number from 1 to 100"


def quality(text):
    if text in judge.LEVELS:
        return text
    if text.isdigit() and 1 <= int(text) <= 100:
        return int(text)
    raise argparse.ArgumentTypeError(QUALITIES)


def clock(text):
    """Seconds, or 1:23:45.6."""
    seconds = 0.0
    try:
        for part in text.split(":"):
            seconds = seconds * 60 + float(part)
    except ValueError:
        raise argparse.ArgumentTypeError("a time is written 83.5 or 1:23.5") from None
    return seconds


def reader():
    r = argparse.ArgumentParser(prog="dynos-render", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    r.add_argument("names", nargs="*", metavar="FILE", help="the film and the export; its ending says the container: " + ", ".join(HOLDS))
    r.add_argument("--quality", type=quality, default="high", help=QUALITIES)
    r.add_argument("--codec", choices=["auto", *NAMES], default="auto")
    r.add_argument("--height", type=int, default=0, help="the shorter side at most")
    r.add_argument("--fps", type=float, default=0, help="pictures in a second at most")
    r.add_argument("--from", dest="begin", type=clock, default=0)
    r.add_argument("--to", dest="end", type=clock, default=0)
    r.add_argument("--size", type=float, default=0, help="megabytes, instead of a quality")
    r.add_argument("--bits", type=int, choices=[8, 10], default=0)
    r.add_argument("--by", choices=["auto", "gpu", "cpu"], default="auto")
    r.add_argument("--encode", action="store_true", help="also what could be copied")
    r.add_argument("--silent", action="store_true", help="without sound")
    r.add_argument("--no-metadata", action="store_true")
    r.add_argument("--replace", action="store_true", help="the export may take the place of a file")
    r.add_argument("--progress", action="store_true", help="tell it on the standard output as ffmpeg does")
    r.add_argument("--report", metavar="FILE", help="what was done and measured, as JSON")
    r.add_argument("--front", action="store_true", help="do not stand behind other programs")
    r.add_argument("--length", type=float, default=0, help="seconds that the arguments after -- make")
    what = r.add_mutually_exclusive_group()
    what.add_argument("--proxy", action="store_true")
    what.add_argument("--check", action="store_true")
    what.add_argument("--advise", action="store_true")
    what.add_argument("--measure", action="store_true")
    return r


def tell(log, film, made):
    """One line for a person."""
    if not log.get("proof"):
        return f"{log['way']}: {log['all']:.1f} s."
    proof, was = log["proof"], os.path.getsize(film.path) if film else 0
    size = f"{os.path.getsize(made) / 1e6:.1f} MB" + (f" (the film: {was / 1e6:.1f} MB)" if was else "")
    return f"{log['way']}: {log['all']:.1f} s, {size}, VMAF {proof['vmaf']:.1f}, {proof['worst']:.1f} where it is hardest."


def export(asked, words):
    from .export import Export, Wish
    from .graph import Graph
    out = os.path.abspath(words[-1] if words else asked.names[-1])
    ending = os.path.splitext(out)[1].lstrip(".").lower()
    if ending not in HOLDS:
        raise Trouble("The name of the export must end in one of: " + ", ".join(HOLDS) + ".")
    if os.path.exists(out) and not asked.replace:
        raise Trouble("There is a file with this name. --replace puts the export in its place.")
    given = [b for a, b in zip(words, words[1:]) if a == "-i"] if words else asked.names[:1]
    if os.path.exists(out) and any(os.path.exists(name) and os.path.samefile(name, out) for name in given):
        raise Trouble("An export never takes the place of the film it is made from.")
    if asked.end and asked.end <= asked.begin:
        raise Trouble("--to is before --from.")
    wish = Wish(asked.quality, asked.codec, asked.height, asked.fps, asked.begin, asked.end, asked.by, 0, int(asked.size * 1e6), asked.bits, asked.silent, not asked.no_metadata, not asked.encode)
    folder = tempfile.mkdtemp(prefix=".dynos-render-", dir=os.path.dirname(out))
    on_stop(folder)
    try:
        film, name = None, "out." + ending
        if words:
            progress = Progress(asked.length or 1, asked.progress)
            work = Graph(words[:-1], out, wish, folder, progress, asked.length)
            progress.length = work.whole_length
        else:
            film = Film(asked.names[0])
            if not film.video:
                raise Trouble("There is no picture in this file.")
            progress = Progress(film.length, asked.progress)
            if asked.proxy:
                from .proxy import proxy
                begin = time.monotonic()
                progress.begin("Making a stand-in", 1)
                proxy(film, name, folder, progress)
                log = {"way": "a stand-in for editing", "all": round(time.monotonic() - begin, 2)}
                return finish(asked, folder, name, out, log, film, progress)
            work = Export(film, out, wish, folder, progress)
            progress.length = work.length
        if asked.size:
            sound = 0 if asked.silent else sum(a.bits or 160000 for a in work.film.audio)
            wish.bits = int(asked.size * 8e6 * 0.97 / (getattr(work, "whole_length", 0) or work.length) - sound)
            if wish.bits < 40000:
                raise Trouble("It cannot be that small.")
        work.run(name)
        return finish(asked, folder, name, out, work.log, film, progress)
    finally:
        shutil.rmtree(folder, ignore_errors=True)


def finish(asked, folder, name, out, log, film, progress):
    os.replace(os.path.join(folder, name), out)
    log["bytes"] = os.path.getsize(out)
    if asked.report:
        with open(asked.report, "w", encoding="utf-8") as file:
            json.dump(log, file, indent=1)
            file.write("\n")
    progress.end()
    print(tell(log, film, out), file=sys.stderr)
    return 0


def check(asked):
    """An export of any program against its film."""
    from .export import Export, Wish
    film, made = Film(asked.names[0]), Film(asked.names[1])
    if not film.video or not made.video:
        raise Trouble("There is no picture in one of them.")
    folder = tempfile.mkdtemp(prefix="dynos-render-", dir=os.environ.get("XDG_RUNTIME_DIR") or None)
    on_stop(folder)
    try:
        m = made.video
        wish = Wish(asked.quality, m.codec if m.codec in NAMES else "h264", min(m.wide, m.high), float(m.rate) if m.rate < film.video.rate * 0.999 else 0, asked.begin, asked.end, depth=m.depth)
        work = Export(film, "x.mkv", wish, folder, Progress(film.length, False))
        score, short = work.prove(os.path.abspath(asked.names[1]), made.packets())
        print(json.dumps({"vmaf": round(score.vmaf, 2), "worst": round(score.worst, 2), "colour": round(score.colour, 1), "reached": short <= 0, "pictures": [len(film.packets()), len(made.packets())]}))
        return 0 if short <= 0 else 1
    finally:
        shutil.rmtree(folder, ignore_errors=True)


def advise(asked):
    """What to tell ffmpeg for a film like this one."""
    from .export import Export, Wish
    folder = tempfile.mkdtemp(prefix="dynos-render-", dir=os.environ.get("XDG_RUNTIME_DIR") or None)
    on_stop(folder)
    try:
        film = Film(asked.names[0])
        if not film.video:
            raise Trouble("There is no picture in this file.")
        work = Export(film, "x.mkv", Wish(asked.quality, asked.codec, by=asked.by, depth=asked.bits), folder, Progress(film.length, False))
        work.quick, work.shape.full = False, False              # the app hands over finished pictures; nothing of them is on the graphics processor
        found = next(work.candidates(), None)
        if not found:
            raise Trouble("This quality is not reached here. " + " ".join(t["why"] for t in work.log["tried"][-2:]))
        way = found["way"]
        print(json.dumps({"way": way.says(), "vmaf": found["vmaf"], "before": way.before(), "filter": way.last(work.shape.depth), "encoder": [str(w) for w in way.encoder(found["value"], work.shape.depth, work.shape.rate)]}))
        return 0
    finally:
        shutil.rmtree(folder, ignore_errors=True)


def main(words):
    if words[:1] == ["--background"]:
        if len(words) < 2:
            raise Trouble("--background needs a command.")
        go_behind([sys.executable, *sys.orig_argv[1:]])
        os.execvp(words[1], words[1:])
    after = []
    if "--" in words:
        words, after = words[:words.index("--")], words[words.index("--") + 1:]
    asked = reader().parse_args(words)
    if asked.measure:
        from .stand import measure
        return measure(asked)
    if len(after) < 3 if after else len(asked.names) != (1 if asked.advise else 2):
        raise Trouble("Say which film, and what the export is called. dynos-render --help tells more.")
    if not after and not os.path.isfile(asked.names[0]):
        raise Trouble(f"There is no file {asked.names[0]}.")
    if shutil.which("ffmpeg") is None:
        raise Trouble("ffmpeg is not installed.")
    if asked.check or asked.advise:
        return (check if asked.check else advise)(asked)
    if not asked.front:
        go_behind([sys.executable, *sys.orig_argv[1:]])
    return export(asked, after)
