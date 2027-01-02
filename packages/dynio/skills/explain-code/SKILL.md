---
name: explain-code
description: Explains what a piece of code does, step by step.
words: explain this/that/selected code/function/script/program/class/snippet/query, explain code, what does this/that/selected code/function/script/program/class/snippet/query do, how does this/that code/function/script/program/class work, jelaskan/terangkan kode/fungsi/skrip/program/potongan ini/itu, jelaskan/terangkan kode, kode/fungsi/skrip/program ini/itu buat/untuk/ngapain/melakukan apa, kode/fungsi/skrip/program ini/itu ngapain, apa fungsi/maksud/arti kode ini/itu, apa yang dilakukan kode/fungsi/skrip/program ini/itu
input: selection, clipboard, file
gives: speech
most: 450
---
Explain the code in the data to somebody who can program but has not seen it before.

Order:
1. One sentence: what it is for.
2. What goes in and what comes out.
3. The steps, in the order in which they run. Call the functions and variables by their names.
4. One thing that is surprising or easy to get wrong in it, if there is one.

Say only what the code shows. If a part comes from somewhere else and is not in the data, say that it is not here. Do not read the code out line by line. At most eight sentences.
