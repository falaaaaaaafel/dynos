"""The eight voices. Each is a mix of Kokoro style vectors, so none of them is the voice of a person.

At least 60 % of every mix comes from British voices, which keeps the accent; the rest gives it a
character of its own. Kokoro learned from public domain, permissive and synthetic speech only.
"""
from collections import namedtuple

Voice = namedtuple("Voice", "name gender about mix speed")

VOICES = [
    Voice("Curielle", "female", "warm and clear", {"bf_emma": 0.65, "af_heart": 0.35}, 1.0),
    Voice("Noethra", "female", "calm and exact", {"bf_isabella": 0.7, "af_kore": 0.3}, 0.96),
    Voice("Faradine", "female", "bright and lively", {"bf_isabella": 0.35, "bf_lily": 0.3, "af_bella": 0.35}, 1.05),
    Voice("Meitna", "female", "soft and quiet", {"bf_emma": 0.6, "af_nicole": 0.4}, 1.0),
    Voice("Newtara", "female", "confident and quick", {"bf_alice": 0.4, "bf_emma": 0.25, "af_aoede": 0.35}, 1.04),
    Voice("Keplen", "male", "friendly and even", {"bm_george": 0.65, "am_michael": 0.35}, 1.0),
    Voice("Bohrin", "male", "deep and unhurried", {"bm_lewis": 0.4, "bm_daniel": 0.3, "am_onyx": 0.3}, 0.95),
    Voice("Galvion", "male", "young and brisk", {"bm_fable": 0.65, "am_puck": 0.35}, 1.05),
]
DEFAULT = "Curielle"
BASES = sorted({base for voice in VOICES for base in voice.mix})


def find(name):
    """The voice with this name, whatever the case; None if there is none."""
    return next((v for v in VOICES if v.name.lower() == str(name).strip().lower()), None)
