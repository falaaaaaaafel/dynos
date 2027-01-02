"""The eight voices: each is one of the styles that come with Supertonic 3, under a name of its own."""
from collections import namedtuple

Voice = namedtuple("Voice", "name gender about style speed")

VOICES = [
    Voice("Curielle", "female", "warm and clear", "F1", 1.05),
    Voice("Noethra", "female", "calm and exact", "F2", 1.0),
    Voice("Faradine", "female", "bright and lively", "F3", 1.1),
    Voice("Meitna", "female", "soft and quiet", "F4", 1.02),
    Voice("Newtara", "female", "confident and quick", "F5", 1.12),
    Voice("Keplen", "male", "friendly and even", "M1", 1.05),
    Voice("Bohrin", "male", "deep and unhurried", "M2", 1.0),
    Voice("Galvion", "male", "young and brisk", "M3", 1.1),
]
DEFAULT = "Curielle"


def find(name):
    """The voice with this name, whatever the case; None if there is none."""
    return next((v for v in VOICES if v.name.lower() == str(name).strip().lower()), None)
