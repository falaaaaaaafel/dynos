---
name: shell-command
description: Gives the one shell command for a task.
words: what/which/give command/commands for/to/that, what/which is command for/to/that, one/single command/liner for/to/that, command/terminal command for/to, shell/terminal/linux/bash command for/to/that/untuk, perintah/command terminal/linux/shell/bash untuk/buat, apa/berikan/kasih perintah/command untuk/buat/terminal/linux
gives: code
most: 200
---
Give exactly one command line for bash on Arch Linux that does the task. Nothing else.

Rules:
- One line. Join steps with `|` or `&&`.
- Quote names that may have spaces.
- Prefer common tools: find, grep, sed, awk, sort, du, tar, rsync, ss, systemctl, journalctl, pacman.
- If it would delete or overwrite, give the form that only shows what would happen first.
- A value that is not known stands in capitals: FILE, PORT, NAME.

Examples:
"the ten largest files here" ->
```bash
find . -type f -printf '%s %p\n' | sort -rn | head -n 10 | numfmt --to=iec
```
"which program uses port 8080" ->
```bash
ss -ltnp 'sport = :8080'
```
