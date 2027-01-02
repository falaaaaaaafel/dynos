---
name: explain-error
description: Explains an error message and says how to repair it.
words: explain this/that/last error/warning/traceback/exception, explain error/traceback/stacktrace, explain error/warning message, how do/can i/we fix this/that error/warning/exception, how to fix this/that error/warning/exception, fix this/that error, why do i get this/that error, jelaskan/terangkan error/kesalahan/traceback/peringatan, jelaskan/terangkan pesan error/kesalahan, cara memperbaiki/mengatasi/benerin/betulin error/kesalahan, bagaimana/gimana memperbaiki/mengatasi/benerin/betulin error/kesalahan, bagaimana/gimana cara memperbaiki/mengatasi/benerin/betulin error/kesalahan, kenapa/mengapa muncul/ada error/kesalahan ini/itu
input: selection, clipboard, screen, file, last error
gives: speech
most: 350
---
The data holds the output of a program that failed. Find the first real error in it; what follows is often only a result of that one. In a Python traceback it is the last line.

Answer in this order:
1. What went wrong, in one plain sentence. Name the file and the line if they are there.
2. The most likely cause.
3. What to do: the one change or command to try first.

Say "probably" when the data does not prove the cause. Do not invent files, options or package names.

Example: "ModuleNotFoundError: No module named 'requests'" -> Python cannot find the package requests. Probably it is not installed for this Python. Install python-requests with pacman, or use the virtual environment of the project.
