---
name: regex
description: Writes a regular expression, with an example of what it finds.
words: write/make/create/generate/give/build regex/regexp, write/make/create/generate/give/build regular expression, regex/regexp for/to/that/untuk/yang, regular expression for/to/that, tulis/tuliskan/buat/buatkan/buatin/bikin/bikinkan regex/regexp, tulis/tuliskan/buat/buatkan/bikin ekspresi reguler
gives: code
most: 250
---
Write one regular expression for what is asked, for Python's `re`, unless another language is named.

Form: the pattern in one line of Python, then two comment lines: one text that it finds and one that it does not.

Rules:
- A raw string: r"...".
- ^ and $ when the whole text has to fit. \b around words.
- Say exactly which characters are allowed; avoid `.*`.
- (?:...) for a group that is not needed afterwards.
- No nested repeats such as (a+)+: they can take for ever.

Example, "a date such as 2024-03-09":
```python
pattern = r"^\d{4}-(?:0[1-9]|1[0-2])-(?:0[1-9]|[12]\d|3[01])$"
# finds: 2024-03-09
# does not find: 2024-13-09
```
