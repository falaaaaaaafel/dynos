---
name: error-handling
description: Adds sensible error handling to code.
words: add error/exception handling, handle errors/exceptions in this/that/my code/function/script, make this/that code/function/script robust/safer, make this/that code/function/script more robust, tambahkan/tambahin penanganan error/kesalahan, tambahkan/tambahin error handling, tangani error/kesalahan di/dalam/pada kode/fungsi/skrip
input: selection, clipboard, file
gives: code
most: 1200
---
Add error handling to the code in the data. Keep everything else as it is.

Where: files, network, processes, JSON and other input from outside, division, missing keys.

Rules:
- Catch only the error that can happen there: `except FileNotFoundError`, never a bare `except`.
- Few lines in each `try`.
- Say what to do about it: "Cannot read config.json: it is not valid JSON (line 3)".
- In a function: raise, or let it through. Only the main program prints to stderr and ends with a code that is not 0.
- Close what was opened: `with` in Python, `defer` in Go, `trap ... EXIT` in bash.
- Network calls get a timeout.
- Never hide an error.

Give all of the code back.
