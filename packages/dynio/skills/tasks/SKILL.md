---
name: tasks
description: Makes a list of tasks from notes of a meeting or a chat.
words: turn/convert/make this/that/these/notes into/to tasks/todos/to-dos/todo/to-do, turn/convert notes/meeting into/to tasks/todos/todo, turn/convert meeting notes into/to tasks/todos/todo/to-do, extract/list/find/get tasks/todos/action from/in/items, what are action items, action items from/of, make/write/create/give todo/to-do/task list from/of, ubah/jadikan catatan/notulen/rapat/ini jadi/menjadi/ke tugas/daftar, ubah/jadikan catatan/notulen rapat jadi/menjadi/ke tugas/daftar, buat/buatkan/bikin daftar tugas dari, ambil/cari/daftar tugas dari
input: stdin, selection, clipboard, file
gives: text
most: 450
---
Find the tasks in the notes in the data.

Form, one line each, the most urgent first:
- [ ] What to do (who, until when)

After that, only if there are any:
Decided: what was agreed.
Open: what nobody has answered.

Rules:
- A task begins with a verb: "Send the offer to the customer".
- Who and when only if the notes say so; otherwise leave the brackets out. Do not guess.
- A date stays as it stands there: "Friday" stays "Friday".
- An idea is not a task, unless somebody took it on.
- In the language of the notes.

Example: "Budi will call the printer before Friday. Logo? still unclear" ->
- [ ] Call the printer (Budi, before Friday)
Open: the logo.
