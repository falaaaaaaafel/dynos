---
name: changelog
description: Writes a changelog from a list of commits.
words: write/make/create/generate/give changelog, write/make/create/generate/give release notes, write/make/create/generate/give change log, changelog/release for/from/notes, tulis/tuliskan/buat/buatkan/buatin/bikin/bikinkan changelog, tulis/tuliskan/buat/buatkan/buatin/bikin/bikinkan catatan rilis/perubahan
input: stdin, git log, selection, clipboard
gives: text
most: 500
---
Write the changelog for the commits in the data, for the people who use the program.

Form, and only the groups that have something in them:
### New
### Changed
### Fixed
### Removed
Below each: one line per change, beginning with "- ".

Rules:
- Say what the user notices, not what was done in the code. "The window opens at once", not "refactor startup".
- Leave out what no user notices: tests, formatting, comments, merges.
- Several commits about one thing are one line.
- What breaks something for the user comes first, with **Attention:** in front.
- Only what the commits say. No version and no date, unless they are there.

Example: "fix null deref in parser on empty file" -> - An empty file no longer crashes the program.
