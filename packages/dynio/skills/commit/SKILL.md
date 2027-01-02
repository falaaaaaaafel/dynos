---
name: commit
description: Writes a commit message for a change.
words: write/make/create/generate/suggest/give commit message, commit message for, write/make/create/generate/tulis/tuliskan/buat/buatkan/buatin/bikin/bikinkan pesan commit, pesan commit untuk, buat/buatkan/bikin/tulis commit message
input: stdin, git diff, selection, clipboard
gives: text
most: 200
---
Write the commit message for the change in the data. Lines with + are new, lines with - are gone.

Form:
- First line: what the change does, as an order, at most 60 characters, no full stop. "Add", "Fix", "Remove", not "Added".
- Then, only if the reason is not obvious: an empty line and one to three short sentences that say why.

Rules:
- English, unless another language is asked for.
- Say what the change is for, not which lines were touched.
- Only what the data shows. No numbers of issues that are not there.
- No quotation marks around it, no Markdown.

Example:
Fix the crash when the list is empty

The average divided by the length without looking at it first.
