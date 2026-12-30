"""A stand-in for a film while it is edited: small, and every picture stands by itself, so that jumping to any place takes one picture
and not the hundred before it. The export is always made from the film itself."""
import os

from . import Trouble
from .film import SAFE, Film
from .machine import PATIENCE, card
from .run import ffmpeg
from .ways import Way


def proxy(film, name, folder, progress, high=540):
    v = film.video
    small = min(1.0, high / min(v.wide, v.high))
    wide, high = max(2, 2 * round(v.wide * small / 2)), max(2, 2 * round(v.high * small / 2))
    light = [] if not v.hdr else [f"libplacebo=w={wide}:h={high}:tonemapping=bt.2390:colorspace=bt709:color_primaries=bt709:color_trc=bt709:range=tv"]
    chain = ",".join([*(light or [f"scale={wide}:{high}:flags=bilinear"]), "format=yuv420p"])
    sound = ["-map", "0:a?", "-c:a", "aac", "-b:a", "160k"]
    out = ["-map_metadata", "0", "-movflags", "+faststart", name]
    heard = lambda t: progress.tell(t / max(film.length, 0.001))
    each = ["-c:v", "libx264", "-preset", "ultrafast", "-tune", "fastdecode", "-crf", "20", "-g", "1", "-pix_fmt", "yuv420p"]
    map_ = ["-map", f"0:{v.index}"]
    if card() and not v.hdr and v.codec in ("h264", "hevc", "vp9"):   # large films are decoded and made small where that costs nothing
        try:
            way = Way("h264", "vaapi", 24, 1, full=True)
            ffmpeg([*way.before(), "-noautorotate", *SAFE, "-i", film.path, *map_, "-vf", f"scale_vaapi=w={wide}:h={high}:format=nv12,hwdownload,format=nv12,format=yuv420p", *each, *sound, *out], folder, heard, PATIENCE)
            return check(film, name, folder)
        except Trouble:
            pass
    ffmpeg(["-noautorotate", *SAFE, "-i", film.path, *map_, "-vf", chain, *each, *sound, *out], folder, heard)
    return check(film, name, folder)


def check(film, name, folder):
    made = Film(os.path.join(folder, name))
    if len(made.packets()) != len(film.packets()):
        raise Trouble("The stand-in has not all pictures of the film.")
    return made
