#!/usr/bin/env python3
"""Stands in for ffmpeg on a computer with Quick Sync that has none: what is meant for the graphics processor is done by the processor, so
the choice between the two can be tested. It cannot say how fast or how good a real one is. FAKE says how it behaves:
    works     as well as it should                      plain     refuses to look ahead
    broken    no encoder starts                         blind     encodes badly, whatever it is asked for
    late      good on samples, bad on the whole film    loses     the last picture of the whole film is missing
    hangs     begins and never goes on"""
import os
import re
import sys
import time

REAL, how, words, made = "/usr/bin/ffmpeg", os.environ.get("FAKE", "works"), sys.argv[1:], []
hard = any(w.endswith(("_qsv", "_vaapi")) for w in words)
whole = "-frames:v" not in words and "null" not in words
i, value, encoder = 0, None, ""
while i < len(words):
    word, after = words[i], words[i + 1] if i + 1 < len(words) else ""
    if word in ("-init_hw_device", "-filter_hw_device", "-hwaccel", "-hwaccel_device", "-hwaccel_output_format", "-extra_hw_frames", "-async_depth", "-rc_mode", "-look_ahead", "-look_ahead_depth", "-b_strategy"):
        if word == "-look_ahead" and how == "plain":
            sys.exit("Selected ratecontrol mode is unsupported")
    elif word == "-global_quality":
        value = after
    elif word == "-c:v" and after.endswith(("_qsv", "_vaapi")):
        encoder = after.split("_")[0]
        made += [word, {"h264": "libx264", "hevc": "libx265", "vp9": "libvpx-vp9"}[encoder]]
    elif word == "-preset" and encoder:
        pass
    elif word == "-profile:v" and encoder:
        pass
    elif word in ("-vf", "-filter_complex"):
        after = re.sub(r"hwupload=extra_hw_frames=\d+", "null", after)
        after = re.sub(r"(?:vpp_qsv|scale_vaapi)=w=(\d+):h=(\d+):format=(\w+):(?:scale_mode|mode)=hq", r"scale=\1:\2:flags=lanczos,format=\3", after)
        made += [word, after]
    else:
        made.append(word)
        i += 1
        continue
    i += 2
if hard:
    with open(os.environ["FAKE_LOG"], "a", encoding="utf-8") as log:
        log.write(" ".join(sys.argv[1:]) + "\n")
    if how == "broken":
        sys.exit("Error creating a MFX session: -9")
    if how == "hangs" and "null" not in words:
        time.sleep(3600)
    bad = how == "blind" or how == "late" and whole
    end = len(made) - 1 if "dynosproof" not in " ".join(words) else made.index("-map", made.index("[dynos]") + 1) - 1
    made[end:end] = ["-preset", "superfast", *(["-crf", "44" if bad else value] if value else [])] + (["-x265-params", "log-level=error"] if encoder == "hevc" else [])
    if how == "loses" and whole:
        made[end:end] = ["-t", "3.9"]
os.execv(REAL, [REAL, *made])
