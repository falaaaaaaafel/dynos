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
| `best`, or 95 | 97 | 95 | half of that distance |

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

