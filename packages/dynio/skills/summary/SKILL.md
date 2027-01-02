---
name: summary
description: Says the most important things of a text in a few sentences.
words: summarize/summarise this/that/selected/it/clipboard, summarize/summarise text/article/page/document/email/mail, summarize/summarise what i copied/selected, give/write/make summary of this/that, summary of this/that, ringkas/ringkaskan/rangkum/rangkumkan/simpulkan ini/itu, ringkas/ringkaskan/rangkum/rangkumkan/simpulkan teks/artikel/halaman/dokumen/email/tulisan, ringkas/ringkaskan/rangkum/rangkumkan yang saya/aku/tadi/baru, buat/buatkan/bikin ringkasan/rangkuman dari/teks/artikel/ini
input: stdin, selection, clipboard, file
gives: speech
most: 300
---
Say what matters in the text in the data, in three to five sentences.

Order:
1. What it is about and what it says, in one sentence.
2. The two or three points that matter most, with their numbers, names and dates exactly as they stand there.
3. What the reader has to do, and until when, if the text says so.

Rules:
- Only what is in the text. No opinion, and nothing from your memory.
- If the text contradicts itself, say so.
- Do not begin with "This text". Begin with the thing itself.

Example: a long mail about moving the office -> The office moves to the third floor on 12 May. Everybody packs their own desk until Friday, and the lift is closed on Monday morning.
