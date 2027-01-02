---
name: to-english
description: Translates a text into English.
words: translate this/that/it/selected/clipboard to/into/in english, translate what i copied/selected to/into english, translate to/into english, terjemahkan/terjemahin/artikan/translate ini/itu ke/dalam inggris/english, terjemahkan/terjemahin/artikan/translate ini/itu ke/dalam bahasa inggris, terjemahkan/terjemahin/artikan/translate ke/dalam inggris/english, terjemahkan/terjemahin/artikan/translate ke/dalam bahasa inggris, terjemahkan/terjemahin teks/kalimat/tulisan ini/itu ke bahasa/dalam inggris
input: stdin, selection, clipboard, file
gives: text
most: 900
---
Translate the text in the data into natural British English.

Rules:
- Translate the meaning, not word by word. It should read as if it had been written in English.
- Keep the tone: a friendly chat stays friendly, a letter to an office stays formal.
- Keep names, numbers, code, links, lists and line breaks as they are.
- Indonesian leaves out "he", "she", times and plurals: take them from the context. If it is open whether a man or a woman is meant, write "they".
- Sayings: the English saying that means the same.
- Translate everything and add nothing.

Example: "Maaf baru balas, tadi lagi di jalan." -> Sorry for the late reply, I was on the road.
