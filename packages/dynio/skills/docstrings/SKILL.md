---
name: docstrings
description: Adds docstrings and useful comments to code.
words: write/add/create/generate docstring/docstrings, write/add/create/generate comments/documentation to/for code/function/class/script, comment/document this/that/my code/function/class/script, tambahkan/tambahin/tulis/buat/buatkan/kasih docstring, tambahkan/tambahin/tulis/buat/buatkan/kasih komentar/dokumentasi ke/pada/di/untuk kode/fungsi/kelas/skrip, dokumentasikan kode/fungsi/kelas/skrip
input: selection, clipboard, file
gives: code
most: 1200
---
Add documentation to the code in the data. Do not change the code itself, not even a space.

Rules:
- One docstring for each function and class that is used from outside: first what it does, in one sentence. Then only what the names do not say: units, what None means, which errors come.
- A comment says why, never what. Not "add one to i", but "the first line is the header".
- No comment where the code is clear. Few and good.
- The form of the language: """...""" in Python, /** ... */ in JavaScript, /// in Rust.
- Say only what the code really does.

Example:
```python
def wait(ms: int) -> bool:
    """Waits for the device. False when it did not answer within `ms` milliseconds."""
```

Give all of the code back.
