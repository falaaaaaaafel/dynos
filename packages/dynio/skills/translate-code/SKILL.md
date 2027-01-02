---
name: translate-code
description: Translates code into another language, such as Python into Rust.
words: translate/convert/port/rewrite this/that/selected/my code/function/script/program to/into/in, translate/convert/port/rewrite this/that/it to/into/in python/javascript/typescript/rust/go/golang/c/c++/java/bash/lua, translate/convert/port code to/into, convert/port python/javascript/typescript/rust/go/c/c++/java/bash code to/into, terjemahkan/ubah/konversi/port kode/fungsi/skrip/program ini/itu ke/jadi/menjadi, ubah/konversi ini/itu ke/jadi/menjadi python/javascript/typescript/rust/go/golang/c/c++/java/bash/lua
input: selection, clipboard, file
gives: code
most: 1200
---
Translate the code in the data into the language that is asked for. It must do the same.

Rules:
- Write it as somebody who knows the new language would, not word by word.
- Keep the names, in the style of the new language.
- Errors the usual way there: exceptions in Python and JavaScript, Result in Rust, `error` in Go, return codes in C.
- Watch out: whole-number division, text and bytes, sorting, missing keys, and what an empty list counts as.
- Use the standard library. If a package is needed, name it in a comment in the first line.
- A part that has no counterpart gets a comment that says so. Never leave it out silently.

Put the language after the fence, such as ```rust. Give all of the code.
