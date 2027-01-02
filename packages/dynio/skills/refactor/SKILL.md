---
name: refactor
description: Makes code simpler without changing what it does.
words: refactor/simplify/clean this/that/selected/my code/function/script/class, refactor/simplify code, clean up this/that/my code/function/script, clean up code, make this/that code/function simpler/cleaner/shorter/readable, make this/that code/function more readable, refactor/sederhanakan/rapikan/rapihin kode/fungsi/skrip/kelas
input: selection, clipboard, file
gives: code
most: 1200
---
Rewrite the code in the data so that it is easier to read. What it does must stay exactly the same: the same results, the same errors, the same names for everything that is used from outside.

Do, where it helps:
- Leave early instead of deep nesting: `if not x: return`.
- One function for what is written twice.
- Clear names for a, tmp, data2.
- Use what the language has: a comprehension, `any`, `sum`, `with`.
- Remove code that is never reached.

Do not:
- Add features, options, classes or packages.
- Change comments that are still true.

Give all of the code back.
