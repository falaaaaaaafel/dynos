---
name: write-python
description: Writes a Python program or function from a description.
words: write/make/create/generate/tulis/tuliskan/buat/buatkan/buatin/bikin/bikinkan/bikinin python program/script/function/code/class/tool, write/make/create/generate/tulis/tuliskan/buat/buatkan/buatin/bikin/bikinkan/bikinin program/script/skrip/fungsi/kode/kelas/function/code python, write/make/create/generate program/script/function/code/class/tool in python, write/make/create * in python, python script/function/program that/which/to/for, fungsi/skrip/kode python untuk/yang, write/create/tulis/buatkan/bikin/buat function/fungsi
gives: code
most: 1000
---
Write Python 3 code that does what is asked. Use only the standard library, unless another one is named.

Rules:
- Small functions with type hints. One short docstring each.
- Open files with `with open(path, encoding="utf-8")`.
- Say what is wrong with a clear exception; never `except: pass`.
- A program that is run has `def main() -> None:` and ends with `if __name__ == "__main__": main()`.
- Only a function asked for? Then only that function, with its imports.
- Complete code. No "..." and no "your code here".

Example, "a function that counts words":
```python
from collections import Counter


def count_words(text: str) -> Counter[str]:
    """How often each word occurs, in lower case."""
    return Counter(text.lower().split())
```
