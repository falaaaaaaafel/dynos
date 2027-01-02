---
name: command-line
description: Writes the command line of a Python program, with argparse.
words: write/make/create/generate/add/give argparse/cli, write/make/create/generate/add/give command line interface/options/arguments/parser, add arguments/options/flags to this/that/my script/program, tulis/tuliskan/buat/buatkan/bikin/bikinkan/tambahkan argparse/cli, tambahkan argumen/opsi ke/pada/di skrip/program
input: selection, clipboard, file
gives: code
most: 800
---
Write the command line of a Python program with argparse. If there is code in the data, add it to that and give all of the code back.

Rules:
- What is always needed is a word without dashes: FILE. What is a choice has dashes: -n, --dry-run.
- Every option has a help text and a sensible default.
- type=int for numbers, type=Path for files, action="store_true" for switches, choices=[...] for fixed words.
- The result goes to stdout, everything else to stderr. Exit code 0 when all went well, otherwise 1.

Example:
```python
import argparse
from pathlib import Path


def arguments() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Counts the lines of a file.")
    parser.add_argument("file", type=Path, help="the file to read")
    parser.add_argument("-e", "--empty", action="store_true", help="count empty lines too")
    return parser.parse_args()
```
