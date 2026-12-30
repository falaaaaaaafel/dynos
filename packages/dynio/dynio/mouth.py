"""The voice: Kokoro-82M with British phonemes from espeak-ng.

It runs as a process of its own, so that all its memory is gone when it ends. One JSON object per
line, sound as base64 of 24 kHz mono 16-bit samples:
  {"say": text, "voice": name}  ->  {"say": text, "pcm": sound}
"""
import base64
import json
import os
import subprocess
import sys

import numpy as np
import onnxruntime as ort

from . import speech, voices

RATE = 24000


class Mouth:
    def __init__(self, folder, threads=4):
        self.folder, self.styles = folder, {}
        options = ort.SessionOptions()
        options.intra_op_num_threads, options.inter_op_num_threads = threads, 1
        options.add_session_config_entry("session.intra_op.allow_spinning", "0")
        options.log_severity_level = 3
        self.model = ort.InferenceSession(os.path.join(folder, "kokoro.onnx"), options, providers=["CPUExecutionProvider"])
        with open(os.path.join(folder, "tokenizer.json"), encoding="utf-8") as f:
            self.ids = json.load(f)["model"]["vocab"]

    def style(self, voice):
        if voice.name not in self.styles:
            self.styles[voice.name] = sum(
                share * np.fromfile(os.path.join(self.folder, base + ".bin"), "<f4").reshape(-1, 1, 256)
                for base, share in voice.mix.items())
        return self.styles[voice.name]

    def say(self, text, voice):
        letters = speech.phonemes(text, espeak)
        ids = [self.ids[c] for c in letters if c in self.ids][:509]
        if not ids:
            return b""
        style = self.style(voice)[len(ids)].astype(np.float32)
        wave = self.model.run(None, {"input_ids": np.array([[0, *ids, 0]], np.int64), "style": style,
                                     "speed": np.array([voice.speed], np.float32)})[0].ravel()
        return tidy(wave).tobytes()


def espeak(words):
    return subprocess.run(["espeak-ng", "-q", "-v", "en-gb", "--ipa", "--tie=^", "--stdin"], input=words + "\n",
                          capture_output=True, text=True, timeout=10).stdout


def tidy(wave):
    """Without the silence around it, at one loudness for all voices, with a short pause after it."""
    loud = np.flatnonzero(np.abs(wave) > 0.01)
    if len(loud):
        wave = wave[max(0, loud[0] - 480):loud[-1] + 1200]
    level = np.sqrt(np.mean(wave ** 2)) or 1
    wave = np.tanh(wave * (0.09 / level)) if level else wave
    return (np.concatenate([wave, np.zeros(RATE // 8, np.float32)]) * 32000).astype("<i2")


def main():
    mouth = Mouth(sys.argv[1])
    for line in sys.stdin:
        job = json.loads(line)
        try:
            pcm = mouth.say(job["say"], voices.find(job["voice"]) or voices.find(voices.DEFAULT))
        except Exception as e:                  # one bad sentence must not take the voice away
            print(type(e).__name__, "while speaking", file=sys.stderr)
            pcm = b""
        print(json.dumps({"say": job["say"], "pcm": base64.b64encode(pcm).decode()}), flush=True)


if __name__ == "__main__":
    main()
