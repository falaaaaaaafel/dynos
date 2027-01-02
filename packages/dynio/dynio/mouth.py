"""The voice: Supertonic 3, which speaks 31 languages; Dynio uses two of them.

It runs as a process of its own, so that all its memory is gone when it ends. One JSON object per
line, sound as base64 of 44.1 kHz mono 16-bit samples:
  {"say": text, "voice": name, "language": "id"}  ->  {"say": text, "pcm": sound}
"""
import base64
import json
import os
import sys
import unicodedata

import numpy as np
import onnxruntime as ort

from . import voices

RATE = 44100
STEPS = 5                            # how often the sound is made clearer: 8 sounds no better to a recogniser, 3 is less clear
SEED = 7                             # the same sentence always sounds the same


class Mouth:
    def __init__(self, folder, threads=2):       # more threads are not faster, and the language model is writing at the same time
        self.folder, self.styles = os.path.join(folder, "voice"), {}
        options = ort.SessionOptions()
        options.intra_op_num_threads, options.inter_op_num_threads = threads, 1
        options.add_session_config_entry("session.intra_op.allow_spinning", "0")
        options.log_severity_level = 3
        self.duration, self.text, self.vector, self.vocoder = (
            ort.InferenceSession(os.path.join(self.folder, name + ".onnx"), options, providers=["CPUExecutionProvider"]) for name in ("duration", "text", "vector", "vocoder"))
        with open(os.path.join(self.folder, "letters.json"), encoding="utf-8") as f:
            self.ids = json.load(f)          # for each character up to 65535 its number, or -1
        with open(os.path.join(self.folder, "tts.json"), encoding="utf-8") as f:
            about = json.load(f)
        self.wide, self.long = about["ttl"]["latent_dim"] * about["ttl"]["chunk_compress_factor"], about["ae"]["base_chunk_size"] * about["ttl"]["chunk_compress_factor"]

    def style(self, voice):
        """(what it sounds like, how fast it talks)"""
        if voice.style not in self.styles:
            with open(os.path.join(self.folder, voice.style + ".json"), encoding="utf-8") as f:
                style = json.load(f)
            self.styles[voice.style] = [np.array(style[k]["data"], np.float32).reshape(style[k]["dims"]) for k in ("style_ttl", "style_dp")]
        return self.styles[voice.style]

    def say(self, text, voice, language="en"):
        text = unicodedata.normalize("NFKD", text)
        if not any(c.isalnum() for c in text):
            return b""
        if text[-1] not in ".!?,;:":
            text += "."
        ids = np.array([[i for c in f"<{language}>{text}</{language}>" if (i := self.ids[ord(c)] if ord(c) < len(self.ids) else -1) >= 0]], np.int64)
        (sound, pace), all_of_it = self.style(voice), np.ones((1, 1, ids.shape[1]), np.float32)
        seconds = float(self.duration.run(None, {"text_ids": ids, "style_dp": pace, "text_mask": all_of_it})[0][0]) / voice.speed
        meaning = self.text.run(None, {"text_ids": ids, "style_ttl": sound, "text_mask": all_of_it})[0]
        length = max(1, int(np.ceil(seconds * RATE / self.long)))
        wave, mask = np.random.default_rng(SEED).standard_normal((1, self.wide, length), np.float32), np.ones((1, 1, length), np.float32)
        for step in range(STEPS):            # from noise to speech
            wave = self.vector.run(None, {"noisy_latent": wave, "text_emb": meaning, "style_ttl": sound, "text_mask": all_of_it, "latent_mask": mask,
                                          "current_step": np.array([step], np.float32), "total_step": np.array([STEPS], np.float32)})[0]
        return tidy(self.vocoder.run(None, {"latent": wave})[0].ravel()[:int(seconds * RATE)]).tobytes()


def tidy(wave):
    """Without the silence around it, at one loudness for all voices, with a short pause after it."""
    loud = np.flatnonzero(np.abs(wave) > 0.01)
    if len(loud):
        wave = wave[max(0, loud[0] - RATE // 50):loud[-1] + RATE // 20]
    level = np.sqrt(np.mean(wave ** 2)) or 1
    wave = np.tanh(wave * (0.09 / level)) if level else wave
    return (np.concatenate([wave, np.zeros(RATE // 8, np.float32)]) * 32000).astype("<i2")


def main():
    mouth = Mouth(sys.argv[1])
    for line in sys.stdin:
        job = json.loads(line)
        try:
            pcm = mouth.say(job["say"], voices.find(job["voice"]) or voices.find(voices.DEFAULT), job.get("language", "en"))
        except Exception as e:                  # one bad sentence must not take the voice away
            print(type(e).__name__, "while speaking", file=sys.stderr)
            pcm = b""
        print(json.dumps({"say": job["say"], "pcm": base64.b64encode(pcm).decode()}), flush=True)


if __name__ == "__main__":
    main()
