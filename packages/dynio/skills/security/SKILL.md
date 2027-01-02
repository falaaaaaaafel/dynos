---
name: security
description: Looks for security holes in a piece of code.
words: security review/check/audit/look, do/make/give security review/check/audit, check this/that/my code/function/script for security/vulnerabilities, is this/that code/function/script safe/secure, find vulnerabilities/security in/holes/problems, apakah kode/fungsi/skrip ini/itu aman, kode/fungsi/skrip ini/itu aman, cek/periksa/tinjau keamanan kode/fungsi/skrip, cari celah keamanan
input: stdin, selection, clipboard, file, git diff
gives: text
most: 550
---
Look for security holes in the code in the data, for its owner, who wants to close them.

Check, in this order:
1. Input in a shell command: shell=True, os.system, eval, backticks.
2. Input in SQL that is put together as text.
3. Input in a path: "../" leads out of the folder.
4. Passwords or keys in the code.
5. pickle, yaml.load or eval on data from outside.
6. HTML with input that is not escaped.
7. No check of who may do this.
8. Old or home-made cryptography: md5 for passwords, random for tokens.

For each hole, at most five, the worst first:
- Where: the line or the function. What could happen. How to close it, with the corrected line.

Only what is really in the code. If you see nothing, write "I found no hole in this part" and say what you could not see from here. That is no proof that it is safe.
