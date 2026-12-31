# Where the work on fast renders stands (31 December)

## Measured, on four threads of a server without a graphics processor

- Quality, pictures, colours, sound, cuts, HDR, broken encoders: `guard.py`, all seven groups pass.
- Time, size, VMAF and SSIM beside an ordinary export: `table.py`; the numbers are in `docs/render.md`.
- A window beside an export: `smooth.sh`; memory: `memory.sh`. The numbers are there too.

## Only the MacBook can say (nothing of this was measured yet)

Quick Sync and VA-API of the Iris Plus 645 were only tried with a stand-in (`fake.py`), never for real. In dynOS on the Mac, installed on a
disk (the live system keeps files in memory, and there is too little), on mains, with nothing else open:

    vainfo --display drm --device /dev/dri/renderD128 | grep -E "Driver version|EncSlice|VLD"
    bash tests/render/mac.sh ~/render-mac                      # 25 minutes; everything ends up in ~/render-mac/mac.txt
    python3 tests/render/guard.py ~/render-guard               # 25 minutes; the same proofs as on the server, now with the real encoders
    python3 tests/render/table.py ~/render-table               # an hour and 3 GB from media.xiph.org (or only `made large`); before and after with the real encoders

The first must name H264 and HEVC with `EncSlice`. In `mac.txt` compare "H.264 by Quick Sync" with "ordinary: x264 medium": seconds, MB, VMAF.
`180 seconds without a pause` says the clock, the warmth and how often it was held back. One film, step by step:

    DYNOS_RENDER_TRACE=1 dynos-render --encode --by gpu --report r.json film.mp4 out.mp4; jq '{way, tried, times, proof}' r.json

`tried` says why an encoder was left out. What failed once is remembered in `~/.cache/dynos/render.json`; delete it after a driver changed.
`--by cpu` leaves the graphics processor out. Is the processor held back? Compare, then put it back:

    powerprofilesctl set performance; DYNOS_RENDER_LASTING=600 dynos-render --measure; powerprofilesctl set balanced

## Open

- `mac.sh` was never run, and the lines about exports in `tests/qemu/desktop.sh` have not been seen passing in the VM.
- Values at which the encoders of the graphics processor begin (`ways.py`, 24, 1.3 VMAF for a step) are guesses. Samples correct them, but
  right ones save a round: take them from `value` in `mac.txt`.
- Momentum and Kinetic encode by themselves: in `packages/crafts/dynos/src/encode.rs` the line with `"-preset", "veryfast"` should become
  `"-preset", "superfast", "-x264-params", "aq-strength=0.3:trellis=1:deadzone-inter=12:deadzone-intra=8"` (measured: +29 % pictures a second
  and +3.9 VMAF at 8 Mbit/s, +11 % and +2.8 at 20 Mbit/s).
- OpenCL (`rusticl`, about 219 MB) is not in the image, as no app of it uses it. darktable and Resolve would: try `RUSTICL_ENABLE=iris`.
