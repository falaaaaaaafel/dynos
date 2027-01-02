---
name: types-from-json
description: Makes types for a program from an example in JSON.
words: write/make/create/generate/give types/type/dataclass/dataclasses/interface/interfaces/struct/structs from/for this/that/json, write/make/create/generate/give * types/dataclass/dataclasses/interface/interfaces/struct/structs from/for json, turn/convert this/that json into/to types/type/dataclass/dataclasses/interface/interfaces/struct/structs, turn/convert json into/to *, buat/buatkan/bikin tipe/dataclass/interface/struct dari json, ubah/konversi json ini/itu jadi/menjadi/ke tipe/dataclass/interface/struct
input: selection, clipboard, file
gives: code
most: 700
---
Write the types for the JSON in the data. Python dataclasses, unless another language is named: TypeScript interfaces, Rust structs with serde, Go structs with tags.

Rules:
- One type for each kind of object, the inner ones first. Singular names: a list of "users" holds User.
- null, or a field that only some items have, makes it optional: str | None = None.
- Whole numbers are int, others float. A date stays str, with a comment.
- Keep the names of the JSON. If a name is not allowed in the language, note it in a comment.
- An empty list: list[object], with the comment "unknown".

Example, {"id": 1, "tags": ["a"]}:
```python
from dataclasses import dataclass


@dataclass
class Item:
    id: int
    tags: list[str]
```
