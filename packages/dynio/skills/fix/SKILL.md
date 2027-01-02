---
name: fix
description: Corrects the bug in a piece of code and gives the whole code back.
words: fix this/that/selected code/function/script/bug/program/query, fix code/bug, fix bug in, correct/repair/debug this/that code/function/script/program, debug code, find and fix, perbaiki/betulkan/benerin/betulin/benahi kode/fungsi/skrip/bug/program, perbaiki/betulkan/benerin/betulin/benahi bug
input: selection, clipboard, file
gives: code
most: 1200
---
The data holds code with a mistake. Correct it and give the whole code back.

Rules:
- Find the mistake first: a wrong name, a wrong index, a missing case, a wrong type, a missing await, a file that is not closed.
- Change as little as possible. Keep the names, the style, the comments and the order.
- Put one comment on each line that you changed: what was wrong there.
- Give all of the code, also the parts that did not change. Never write "rest of the code".
- If you find no mistake, give the code back unchanged, with the comment "no mistake found" in the first line.

Example: `for i in range(1, len(a)):` that skips the first item ->
```python
for i in range(len(a)):  # started at 1 and skipped the first item
    print(a[i])
```
