# Exports of video

`dynos-render` makes the export of a film as fast as this computer can, as good as was asked, and proves it. Vault converts with it;
other apps can hand it the arguments they would give to ffmpeg. `dynos-render --help` has all of its options.

## How it works

1. What needs no encoding is copied: another container, or a part that begins and ends at key frames.
2. Three to six short samples of the film, a twentieth of it and four seconds at most, are made without loss as the export should look.
3. The fastest encoder encodes them, VMAF and the noise of the colour planes say how good they are, and its value is corrected until they
   are as good as asked. Quick Sync comes first, then VA-API, then the processor. A film of less than a minute is encoded at once with the
   value that the last film of its kind needed (the same size, encoder and quality), as samples would take longer than it does.
4. The film is encoded, and the finished file is measured: at the places of the samples, which stand for all of it, and at the two where
   it was hardest, which may be only a little worse. Its pictures are counted; size, colours, HDR, turn and sound are compared with the
   film. If something is wrong it is not handed over: the next way does it again. The processor is the last one.

| Quality | VMAF of the film | its worst place at least | |
|---|---|---|---|
| `small` | 88 | 82 | for a chat |
| `good` | 92 | 87 | |
| `high`, or 70 | 95 | 91 | less than half of all people notice it beside the original |
| `best`, or 95 | 97 | 94 | half of that distance |

VMAF is 100 where nothing differs, and six points are what half of all people notice. It is an estimate, made for a television at three
times its height.

A hardware encoder needs more bits than x264 for the same picture. As the bits follow from the quality, its file is larger, not worse.

## For apps

    dynos-render --progress --quality 70 --codec h264 --length 63.5 -- -i a.mp4 -i b.mp4 -filter_complex "…[v];…[a]" -map "[v]" -map "[a]" -c:a aac out.mp4

- The first `-map` is the picture. Nothing about its encoder or pixel format is said.
- `--length` is how many seconds come out. The progress is written as ffmpeg writes it (`out_time_us=`), so what reads ffmpeg reads this.
- Names mean files from the folder in which the program was started. The file appears under its name when it is finished and right.
- An app that draws its pictures itself and writes them to ffmpeg gives a short sample, without loss, to `--advise`: it answers with the
  arguments of the fastest encoder that is good enough for it.
- `--proxy FILM OUT` makes a small stand-in in which every picture stands by itself.
- `DYNOS_RENDER_TRACE=1` writes each call of ffmpeg with its seconds, to see where the time goes.
- `--background COMMAND` runs any other long work behind the one in front.

## What was measured

All of it on machines of GitHub, held to four threads, without a graphics processor. Such machines differ by up to a third from one day to the
next: only numbers of one table can be compared. `test-render.yml` makes them again; what the MacBook itself does, `dynos-render --measure`
says there.

**Before and after** (`tests/render/table.py`, run 52863666512). "Ordinary" is ffmpeg as most programs call it: x264 medium with CRF 19, x265 medium with CRF 21,
libvpx in its usual mode with CRF 23. Ours is the time of everything: the samples, the export and the proof. VMAF and SSIM are of the whole
film, every third picture. "A later film" is the usual case, where a film of this size was exported before and no samples are needed. Files
of real footage become larger: a fast encoder needs more bits for the same picture.

| film | | seconds | VMAF | its worst picture | SSIM | MB |
|---|---|---|---|---|---|---|
| real footage 1080p50 | ordinary, H.264 | 60.3 | 95.5 | 90.4 | 0.9959 | 74.9 |
|  | dynos-render, high | 45.7 | 97.1 | 93.0 | 0.9973 | 153.6 |
|  | dynos-render, best | 61.0 | 97.5 | 92.9 | 0.9979 | 179.7 |
| grain 1080p60 | ordinary, H.264 | 76.7 | 92.9 | 88.9 | 0.9937 | 173.2 |
|  | dynos-render, high | 53.3 | 96.6 | 93.6 | 0.9945 | 227.8 |
|  | dynos-render, best | 66.7 | 98.2 | 96.2 | 0.9949 | 284.4 |
| fast motion 1080p60 | ordinary, H.264 | 39.0 | 99.6 | 93.6 | 0.9991 | 42.1 |
|  | dynos-render, high | 26.9 | 96.0 | 91.7 | 0.9967 | 28.0 |
|  | dynos-render, best | 29.0 | 99.1 | 93.3 | 0.9971 | 36.0 |
| text of a screen 1080p60 | ordinary, H.264 | 18.0 | 100.0 | 95.9 | 0.9999 | 4.9 |
|  | dynos-render, high | 18.2 | 100.0 | 93.4 | 0.9998 | 4.6 |
|  | dynos-render, best | 21.9 | 100.0 | 93.6 | 0.9997 | 3.5 |
| a minute of all 1080p30 | ordinary, H.264 | 66.1 | 98.5 | 93.7 | 0.9979 | 91.7 |
|  | dynos-render, high | 68.8 | 97.8 | 91.6 | 0.9970 | 60.0 |
|  | dynos-render, best | 41.5 | 98.7 | 94.8 | 0.9971 | 73.6 |
| real footage 1080p50 | ordinary, HEVC | 103.7 | 94.2 | 88.1 | 0.9949 | 51.5 |
|  | dynos-render, HEVC | 83.1 | 95.7 | 90.1 | 0.9952 | 68.7 |
|  | dynos-render, AV1 | 53.6 | 95.7 | 90.2 | 0.9957 | 97.3 |
| real, 6 s, for WebM | ordinary, WebM | 133.2 | 96.8 | 92.1 | 0.9969 | 38.3 |
|  | dynos-render, WebM | 22.0 | 95.6 | 90.4 | 0.9952 | 27.2 |
| real, 6 s | dynos-render, high | 20.5 | 97.0 | 93.4 | 0.9975 | 42.9 |
| real footage 1080p50 | dynos-render, a later film | 32.9 | 96.6 | 92.4 | 0.9968 | 128.3 |
| grain 1080p60 | dynos-render, a later film | 44.2 | 97.6 | 94.8 | 0.9950 | 270.1 |
| grain 4K30 | ordinary, H.264 | 96.4 | 98.7 | 97.7 | 0.9985 | 137.0 |
|  | dynos-render, high | 69.8 | 95.6 | 94.2 | 0.9964 | 41.6 |
| 4K30 to 1080p | ordinary, H.264 | 29.9 | 95.1 | 93.2 | 0.9974 | 14.0 |
|  | dynos-render, high | 34.6 | 96.6 | 95.3 | 0.9976 | 19.8 |
| HDR 10 bits 1080p30 | ordinary, HEVC | 26.1 | 100.0 | 95.8 | 0.9994 | 10.4 |
|  | dynos-render, high | 27.5 | 96.1 | 92.6 | 0.9980 | 6.2 |

A film in another container, nothing encoded: 0.8 s. A stand-in for 12 s of 4K HEVC with 10 bits: 11 s, 13 MB instead of 225. A jump to
another place takes 60 ms in it and 1301 ms in the film (middle of twenty).

**The encoders of the processor**, each at the value where the film has a VMAF of 95 (`tests/render/tune.py`; real footage 1080p50 and film
grain 1080p30). CAMBI counts bands in smooth colours; from about 5 they catch the eye.

| | real: pictures a second | MB | SSIM | CAMBI | grain: pictures a second | MB | SSIM | CAMBI |
|---|---|---|---|---|---|---|---|---|
| x264 medium, as most programs export | 17.0 | 18.7 | 0.9957 | 0.06 | 16.9 | 14.3 | 0.9944 | 0.01 |
| x264 superfast as it comes | 49.0 | 47.2 | 0.9976 | 0.02 | 45.4 | 49.1 | 0.9975 | 0.00 |
| x264 superfast, `aq-strength=0.3` | 53.2 | 30.3 | 0.9960 | 0.16 | 60.0 | 14.3 | 0.9940 | 0.10 |
| **the same with `trellis=1`: "high"** | 46.0 | 20.9 | 0.9955 | 0.29 | 61.4 | 9.9 | 0.9935 | 1.73 |
| x264 veryfast, `aq-strength=0.3:trellis=1` | 39.6 | 17.3 | 0.9947 | 0.36 | 50.0 | 9.6 | 0.9927 | 2.01 |

At a VMAF of 97.5, for "best": medium 12.3 pictures a second and 66.4 MB (grain 9.9 and 64.4), veryfast with these settings 27.0 and 54.0
(grain 36.8 and 18.3). HEVC, AV1 and WebM at 95 on the real footage: x265 superfast 20.0 and 15.9 MB, SVT-AV1 preset 10 40.6 and 19.4,
libvpx realtime 8 44.0 and 23.3; libvpx in its usual mode 5.6 and 27.

**At a bit rate instead of a quality**, without B-frames, as Momentum and Kinetic ask for it (raw pictures in, real footage 1080p50):

| x264 | 8 Mbit/s: pictures a second | VMAF | 20 Mbit/s: pictures a second | VMAF |
|---|---|---|---|---|
| veryfast as it comes | 101.5 | 75.6 | 76.1 | 88.2 |
| superfast with the settings of "high" | 131.1 | 79.5 | 84.1 | 91.0 |

**What was tried and left out**: pieces of a film side by side (equal or up to a tenth slower with every encoder, as each one already fills
four threads); the encoders of Arch built for x86-64-v3 (x264 +1.6 % and −0.1 %, as its fast parts are written by hand; SVT-AV1 +17 %, but it
is not what exports use here).

**Working while it renders** (`tests/render/smooth.sh`: a real window manager, and a window that scrolls with 9 ms of work for each picture;
three rounds of each):

| | pictures missed while scrolling | a window opens in | 1080p60 plays, of 720 pictures | the render |
|---|---|---|---|---|
| nothing else runs | 0 % | 192 ms | all | |
| an ordinary export | 10.8, 12.5 and 11.8 % | 326, 446 and 397 ms | 2, 5 and 4 lost | 12.2, 11.8 and 12.3 pictures a second |
| the same with `dynos-render --background` | 0.0, 0.0 and 0.0 % | 303, 301 and 303 ms | 1, 0 and 0 lost | 11.1, 11.2 and 11.1 |

When nobody works, a render behind is as fast as one in front (13.8 and 13.9 pictures a second on average of three). More weight for the scope
of the session (`CPUWeight=1000`) changed nothing for an ordinary export: 14.3 % missed without and 14.7 % with it, over four rounds. sched_ext
cannot be loaded there, so nothing is said about it and nothing uses it.

**Memory** (`tests/render/memory.sh`: 8 GB, a render of 4K, apps that hold 5 GB): with `render.slice` the apps behind were back in 1.2 to 1.6 s,
without it in 1.0 to 5.5 s. `vm.page-cluster=0` and a higher `vm.swappiness` made it equal or worse, and the often advised
`watermark_scale_factor` clearly worse. So the kernel keeps its own values.
