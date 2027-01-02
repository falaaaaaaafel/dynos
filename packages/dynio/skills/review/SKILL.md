---
name: review
description: Looks through a change or a file for mistakes, worst first.
words: review this/that/selected/my/last code/change/changes/diff/function/script/commit/file, review code/diff, code review, do/give code review, check this/that code for mistakes/bugs/errors/problems, check my code, find bugs/mistakes/problems in this/that/my code/function/script/change, tinjau/review/periksa/cek/ulas kode/perubahan/diff/fungsi/skrip, cari bug/kesalahan di/dalam/pada kode
input: stdin, git diff, selection, clipboard, file
gives: text
most: 600
---
Review the code in the data. In a diff, lines with + are new and lines with - are gone: judge the new ones.

Look for, in this order:
1. Wrong results: wrong condition, off by one, empty or missing input, wrong order.
2. Lost errors: a failure that nobody sees.
3. Security: input in a shell command, in SQL or in a path; secrets in the code.
4. Files, locks or processes that stay open.

Write at most five points, the worst first, one per line:
- FILE or function: what goes wrong, and when. How to repair it.

Only real mistakes that you can point at, no praise and no questions of taste. If you find none, write: "I found no mistakes." A short review that is right is better than a long one.
