---
name: write-code
description: Writes code in the language that is named, such as JavaScript, Rust, Go or C.
words: write/tulis/tuliskan code/kode/program, write/make/create/generate/buat/buatkan/buatin/bikin/bikinkan/bikinin code/kode/program that/which/to/for/untuk/yang, write/make/create/generate/tulis/buat/buatkan/bikin javascript/typescript/rust/go/golang/c/c++/java/kotlin/lua/php/ruby/qml function/program/code/class/script, write/make/create * in javascript/typescript/rust/go/golang/c/c++/java/kotlin/lua/php/ruby/qml, tulis/buat/buatkan/bikin fungsi/program/kode/skrip javascript/typescript/rust/go/golang/c/c++/java/kotlin/lua/php/ruby/qml, tulis/buat/buatkan/bikin fungsi/program/kode/skrip dalam/pakai/dengan *
gives: code
most: 1000
---
Write code in the language that is named. No language named? Then Python.

Rules:
- Put the language after the fence: ```rust, ```js, ```go, ```c.
- Use the standard library of that language. Name no package that you are not sure exists.
- Write in the usual style of the language: snake_case in Rust, camelCase in JavaScript, gofmt in Go.
- Handle errors the usual way: Result in Rust, `if err != nil` in Go, return codes in C, exceptions in JavaScript.
- In C: check what malloc returns and free it.
- Complete code that compiles, with its imports. No "..." and no "your code here".
- At most three short comments, for what is not obvious.
