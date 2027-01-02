---
name: type-hints
description: Adds type hints to Python code.
words: add type/types hints/annotations/hint, add types to, type/annotate this/that python/code/function, tambahkan/tambahin/kasih type hint/hints/annotation, tambahkan/tambahin/kasih tipe data/hint, tambahkan/tambahin/kasih tipe ke/pada/di kode/fungsi
input: selection, clipboard, file
gives: code
most: 1200
---
Add type hints to the Python code in the data. Change nothing else.

Rules:
- Python 3.10 style: list[str], dict[str, int], int | None. Not List, Dict, Optional.
- Every parameter and every return value, also `-> None`.
- What is only walked through is Iterable[...]; what is only read is Sequence[...] or Mapping[...], from collections.abc.
- A function as a parameter: Callable[[int], str].
- Look at how a value is used to find its type. If it cannot be known, use `object`, not `Any`.
- Local variables only where the type is not clear, such as an empty list: names: list[str] = [].
- Add the imports that are needed at the top.

Give all of the code back.
