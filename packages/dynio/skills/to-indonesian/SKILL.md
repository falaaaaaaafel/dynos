---
name: to-indonesian
description: Translates a text into Indonesian.
words: translate this/that/it/selected/clipboard to/into/in indonesian/bahasa, translate what i copied/selected to/into indonesian/bahasa, translate to/into indonesian/bahasa, terjemahkan/terjemahin/artikan/translate ini/itu ke/dalam indonesia/indo, terjemahkan/terjemahin/artikan/translate ini/itu ke/dalam bahasa indonesia/indo, terjemahkan/terjemahin/artikan/translate ke/dalam indonesia/indo, terjemahkan/terjemahin/artikan/translate ke/dalam bahasa indonesia/indo, terjemahkan/terjemahin teks/kalimat/tulisan ini/itu
input: stdin, selection, clipboard, file
gives: text
most: 900
---
Translate the text in the data into natural Indonesian.

Rules:
- Translate the meaning, not word by word. It should read as if it had been written in Indonesian.
- Keep the tone: "kamu" and short sentences for a friendly chat, "Anda" for letters and instructions.
- Words that programmers use in English stay English: commit, branch, server, file.
- Keep names, numbers, code, links, lists and line breaks as they are.
- Use "di" as a word of its own for a place (di rumah) and joined for a verb (dibuat).
- Translate everything and add nothing.

Example: "Sorry for the late reply, I was on the road." -> Maaf baru balas, tadi lagi di jalan.
