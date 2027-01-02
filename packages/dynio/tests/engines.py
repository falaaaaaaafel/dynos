"""engines.py DYNIO-EARS MODELS: the real engines. Every voice says a sentence in both languages and it is heard again; silence and noise are not."""
import asyncio
import random
import re
import sys
import time

import numpy as np

from dynio import audio, mouth, voices

SENTENCES = {"id": "Airnya baru saja mendidih, dan sore ini cuacanya cerah untuk berjalan kaki.", "en": "The kettle has just boiled, and it is a lovely afternoon for a walk."}


def words(text):
    return re.findall(r"[a-z]+", text.lower())


def pitch(wave, rate=mouth.RATE, frame=mouth.RATE // 20):
    """The middle pitch in Hz: where the sound of each 50 ms is most like itself a little later (autocorrelation)."""
    found = []
    for i in range(0, len(wave) - frame, frame):
        x = wave[i:i + frame] - wave[i:i + frame].mean()
        alike = np.correlate(x, x, "full")[frame - 1:]
        low, high = rate // 400, rate // 60
        best = low + alike[low:high].argmax()
        if x.std() > 0.03 and alike[best] > 0.5 * alike[0]:
            found.append(rate / best)
    return float(np.median(found))


async def hear(ears, pcm):
    done = asyncio.get_running_loop().create_future()
    ears.on_text = lambda text, language, final: final and done.set_result((text, language))
    ears.on_fault = lambda text: done.done() or done.set_exception(OSError(text))
    for i in range(0, len(pcm), 1024):
        ears.tell("a", pcm[i:i + 1024])
    start = time.monotonic()
    ears.tell("e")
    return (*await asyncio.wait_for(done, 120), time.monotonic() - start)


async def hear_early(ears, pcm):
    """As at a pause: the words are asked for before the end, and the end is said a little later. When nothing was spoken in between they are
    there once, and as the last; when something was, all of it is."""
    for more in (b"", pcm):
        got, done = [], asyncio.Event()
        ears.on_text = lambda text, language, final: (got.append((text, final)), final and done.set())
        ears.tell("a", pcm)
        ears.tell("s")
        await asyncio.sleep(0.1)
        ears.tell("a", more or b"\0\0" * 8000)
        ears.tell("e")
        await asyncio.wait_for(done.wait(), 120)
        await asyncio.sleep(0.2)
        said = len(re.findall("kettle", got[-1][0]))
        assert [final for _, final in got][-1:] == [True] and sum(final for _, final in got) == 1 and said == (2 if more else 1), got


async def main(program, models):
    ears, speaker = audio.Ears(models, "", program), mouth.Mouth(models)
    await ears.start()
    silence = b"\0\0" * 16000
    for name, pcm in (("silence", silence * 3), ("noise", np.array([random.gauss(0, 900) for _ in range(48000)], "<i2").tobytes())):
        text, _, _ = await hear(ears, pcm)
        print(f"{name}: {text!r}")
        assert text == "", f"heard {text!r} in {name}"
    pitches = {}
    for v in voices.VOICES:
        for spoken, sentence in SENTENCES.items():
            start = time.monotonic()
            sound = np.frombuffer(speaker.say(sentence, v, spoken), "<i2") / 32768
            took, length = time.monotonic() - start, len(sound) / mouth.RATE
            assert 2 < length < 8 and 0.03 < sound.std() < 0.2 and abs(sound).max() <= 1, f"{v.name}: {length:.1f} s, level {sound.std():.3f}"
            pitches[v.name] = pitch(sound)
            at16 = np.interp(np.arange(0, len(sound), mouth.RATE / audio.HEAR), np.arange(len(sound)), sound)
            text, language, wait = await hear(ears, silence + (at16 * 32767).astype("<i2").tobytes() + silence)
            print(f"{v.name}: {pitches[v.name]:.0f} Hz, level {sound.std():.3f}, spoken in {took / length:.2f} of its length, heard after {wait:.2f} s: {text}")
            assert language == spoken and len(set(words(sentence)) & set(words(text))) >= 0.75 * len(set(words(sentence))), f"{v.name} was not understood"
    await hear_early(ears, silence + (at16 * 32767).astype("<i2").tobytes() + silence)
    of = lambda gender: [pitches[v.name] for v in voices.VOICES if v.gender == gender]
    assert min(of("female")) > max(of("male")), pitches
    await ears.stop()

asyncio.run(main(*sys.argv[1:]))
