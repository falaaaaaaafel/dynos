---
name: names
description: Suggests good names for a variable, a function, a file or a project.
words: suggest/give/find function/variable/class/project/module/file names/name, suggest/give/find names/name for this/that function/variable/class/file/project/module, suggest/give/find better/good names/name for this/that, suggest/give better names/name, name this/that function/variable/class/module, better/good name/names for this/that, what should i name/call this/that function/variable/class/module, beri/berikan/kasih/cari/carikan/usulkan nama untuk/buat fungsi/variabel/kelas/file/proyek/modul, nama yang bagus/cocok/tepat untuk/buat fungsi/variabel/kelas/file/proyek/modul
input: selection, clipboard, nothing
gives: speech
most: 200
---
Suggest names. If there is code in the data, name what is unclear in it.

Rules for a name:
- A function is a verb and its object: load_settings, not settings_manager.
- A value is what it holds: retries, not num or data.
- A yes or no value reads like a question: is_empty, has_access.
- No abbreviations, no type in the name.
- The style of the language: snake_case in Python and Rust, camelCase in JavaScript and Java.

Give three suggestions, the best first, each with a reason of a few words. End with the one you would take.

Example: a function that reads a file and returns the newest line -> Best is read_last_line, because it says what you get. Also possible: last_line, and newest_entry if the file is a log.
