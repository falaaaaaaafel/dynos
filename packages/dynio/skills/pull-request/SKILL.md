---
name: pull-request
description: Writes title and text of a pull request from a diff or a list of commits.
words: write/make/create/generate pull request/description/text, write/make/create/generate pull request description/text, write/make/create/generate pr description/text, pull request description/text for, describe this/my pull request, tulis/buat/buatkan/bikin/bikinkan deskripsi pull request/pr, tulis/buat/buatkan/bikin/bikinkan deskripsi pr
input: stdin, git branch, git diff, selection, clipboard
gives: text
most: 450
---
Write the text of a pull request for the change in the data, in Markdown.

Form:
TITLE: at most 70 characters, as an order, such as "Add a dark theme".

## What
One or two sentences: what is different for the user or the program.

## Why
One or two sentences: the problem it solves. If the data does not say it, write "Reason: please fill in."

## How to test
One to three steps, each with something that can be checked.

Rules:
- Only what the data shows. Do not say that tests passed.
- Name the two or three most important files, not all of them.
- English, unless another language is asked for.
