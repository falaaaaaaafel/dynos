"""The films that the export is measured with. Made by ffmpeg, so that nothing has to be stored and every run has the same ones:
film grain, a page of text that scrolls (a recording of a screen), slow gradients, fast motion; and, where there is a network,
pieces of real footage that Xiph keeps for tests of codecs. Each second begins with a flash and a beep, for the sync of sound."""
import os
import subprocess
import urllib.request

FLASH = "drawbox=x=0:y=0:w=iw/16:h=ih/9:color=white:t=fill:enable='lt(mod(t,1),{one})',drawbox=x=0:y=0:w=iw/16:h=ih/9:color=black:t=fill:enable='gte(mod(t,1),{one})'"
BEEP = "aevalsrc='0.5*sin(2*PI*1000*t)*lt(mod(t,1),0.05)|0.5*sin(2*PI*1000*t)*lt(mod(t,1),0.05)':s=48000:c=stereo"
XIPH = "https://media.xiph.org/video/derf/y4m/"
REAL = {"crowd": ("crowd_run_1080p50.y4m", 50), "town": ("old_town_cross_1080p50.y4m", 50), "street": ("pedestrian_area_1080p25.y4m", 25)}


def ffmpeg(*arguments):
    subprocess.run(["ffmpeg", "-hide_banner", "-nostdin", "-v", "error", "-y", *map(str, arguments)], check=True)


def picture(kind, size, rate, folder):
    """The source filter of a film, without its flash."""
    wide, high = map(int, size.split("x"))
    if kind == "grain":
        return f"mandelbrot=s={size}:r={rate}:end_scale=0.02:end_pts=900,eq=saturation=0.7,noise=c0s=9:c1s=4:c2s=4:allf=t+u"
    if kind == "text":
        page = os.path.join(folder, "page.txt")
        with open(page, "w", encoding="utf-8") as file:
            words = "The export of a film keeps its quality and takes a part of the time; every number here is measured. " * 3
            file.write("\n".join(f"{i:4}  {words[i % 90:][:150]}" for i in range(400)))
        return (f"color=c=0xfafafa:s={size}:r={rate},drawtext=fontfile=/usr/share/fonts/liberation/LiberationSans-Regular.ttf:textfile={page}:"
                f"fontsize={high // 45}:fontcolor=0x202020:line_spacing={high // 120}:x={wide // 12}:y={high // 10}-t*{high // 6}")
    if kind == "gradient":
        return f"gradients=s={size}:r={rate}:c0=0x101830:c1=0x305078:c2=0x182028:c3=0x503048:nb_colors=4:speed=0.012:seed=7"
    if kind == "motion":
        return f"mandelbrot=s={size}:r={rate}:start_scale=0.3:end_scale=0.2:end_pts=9000,scroll=h=0.011:v=0.006,rotate=0.12*sin(t*2.4):c=0x203040"
    raise SystemExit(f"no such film: {kind}")


def make(kind, path, size="1920x1080", rate=60, seconds=12, bits=8, codec="h264", hdr=False, extra=()):
    """One film as a camera would write it: H.264 or HEVC at a high rate, a key frame each second or two, sound as AAC."""
    if os.path.exists(path):
        return path
    folder = os.path.dirname(path)
    form = "yuv420p10le" if bits > 8 else "yuv420p"
    colour = ("bt2020", "smpte2084", "bt2020nc") if hdr else ("bt709", "bt709", "bt709")
    tags = f"setparams=range=tv:color_primaries={colour[0]}:color_trc={colour[1]}:colorspace={colour[2]}"
    graph = f"{picture(kind, size, rate, folder)},{FLASH.format(one=1 / rate)},scale=out_color_matrix={colour[2] if not hdr else 'bt2020'}:out_range=tv,format={form},{tags}"
    if codec == "hevc":
        how = ["-c:v", "libx265", "-preset", "ultrafast", "-crf", "14", "-tag:v", "hvc1", "-x265-params", "log-level=error:keyint=%d" % (rate * 2)
               + (":hdr10=1:master-display=G(13250,34500)B(7500,3000)R(34000,16000)WP(15635,16450)L(10000000,1):max-cll=1000,400" if hdr else "")]
    else:
        how = ["-c:v", "libx264", "-preset", "veryfast", "-crf", "12", "-g", rate, "-sc_threshold", 0]
    ffmpeg("-f", "lavfi", "-i", graph, "-f", "lavfi", "-i", BEEP, "-t", seconds, *how, "-c:a", "aac", "-b:a", "192k", *extra, path)
    return path


def real(path, seconds=3):
    """Real footage: a few seconds each of a crowd, a town from the air and a street, one after the other. None without a network."""
    if os.path.exists(path):
        return path
    folder, parts = os.path.dirname(path), []
    for name, (at, rate) in REAL.items():
        part = os.path.join(folder, name + ".y4m")
        want = int((1920 * 1080 * 3 // 2 + 6) * rate * seconds + 200)
        try:
            ask = urllib.request.Request(XIPH + at, headers={"Range": f"bytes=0-{want}", "User-Agent": "curl"})
            with urllib.request.urlopen(ask, timeout=60) as answer, open(part, "wb") as file:
                while piece := answer.read(1 << 20):
                    file.write(piece)
        except OSError as error:
            print("no real footage:", error)
            return None
        parts.append((part, rate))
    inputs = [word for part, _ in parts for word in ("-i", part)]
    joined = "".join(f"[{i}:v]fps=50,format=yuv420p,setparams=range=tv:color_primaries=bt709:color_trc=bt709:colorspace=bt709[v{i}];" for i in range(len(parts)))
    ffmpeg(*inputs, "-f", "lavfi", "-t", seconds * len(parts), "-i", BEEP, "-filter_complex",
           joined + "".join(f"[v{i}]" for i in range(len(parts))) + f"concat=n={len(parts)}[v]", "-map", "[v]", "-map", f"{len(parts)}:a", "-shortest",
           "-c:v", "libx264", "-preset", "veryfast", "-crf", "12", "-g", "50", "-c:a", "aac", path)
    for part, _ in parts:
        os.remove(part)
    return path


def parts(path, seconds, rate=30):
    """A film as people cut them: grain, motion and text one after the other, so many seconds of each."""
    names = [make(kind, f"{path}-{kind}.mp4", rate=rate, seconds=seconds) for kind in ("grain", "motion", "text")]
    with open(path + ".txt", "w", encoding="utf-8") as file:
        file.writelines(f"file {os.path.basename(n)}\n" for n in names)
    ffmpeg("-f", "concat", "-i", path + ".txt", "-c", "copy", path)
    return path
