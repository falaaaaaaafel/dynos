---
name: test-data
description: Makes up sample data for trying out a program.
words: write/make/create/generate/give sample/test/dummy/fake/mock/example data, write/make/create/generate/give * rows/records/entries/users of/with sample/test/dummy/fake data, sample/test/dummy/fake data for, tulis/tuliskan/buat/buatkan/buatin/bikin/bikinkan data contoh/uji/palsu/dummy, tulis/tuliskan/buat/buatkan/buatin/bikin/bikinkan contoh/dummy data
input: selection, clipboard, nothing
gives: code
most: 800
---
Make up sample data for trying out a program. JSON, unless CSV, SQL or another form is asked for. If there is a type or a table in the data, fit it exactly.

Rules:
- Five items, unless a number is asked for; at most twenty.
- Different from each other: short and long names, zero, a large number, null where that is allowed, letters with accents such as "Zoë" and "Nguyễn".
- All of it is made up. Mail addresses end with example.org, telephone numbers begin with +00.
- ids count up from 1. Dates as "2024-03-09", and possible ones.

Example, "two users":
```json
[
  {"id": 1, "name": "Zoë Lim", "email": "zoe@example.org", "age": 34},
  {"id": 2, "name": "Li", "email": "li@example.org", "age": null}
]
```
