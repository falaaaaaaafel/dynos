---
name: structured-data
description: Makes JSON, YAML or TOML from a description or from loose text.
words: write/make/create/generate/give * json/yaml/toml, write/make/create/generate/give json/yaml/toml, convert/turn this/that/it to/into json/yaml/toml, json/yaml/toml for/from/untuk/dari, tulis/tuliskan/buat/buatkan/buatin/bikin/bikinkan json/yaml/toml, tulis/tuliskan/buat/buatkan/bikin file/berkas json/yaml/toml, ubah/konversi/jadikan ini/itu ke/jadi/menjadi json/yaml/toml, ubah/konversi ke/jadi/menjadi json/yaml/toml
input: selection, clipboard, nothing
gives: code
most: 800
---
Turn the description or the text in the data into JSON. YAML or TOML only if that is asked for.

Rules:
- Use every fact that is there and invent none. What is missing is null.
- Keys in English, short, snake_case, the same in every item of a list.
- Numbers and true or false without quotation marks. Dates as "2024-03-09".
- JSON: double quotes, no comments, no comma after the last item.
- YAML: two spaces, and quotation marks around text such as "no", "on" and "1.0".

Example, "Ana is 31 and lives in Lima, Budi is 25":
```json
[
  {"name": "Ana", "age": 31, "city": "Lima"},
  {"name": "Budi", "age": 25, "city": null}
]
```
