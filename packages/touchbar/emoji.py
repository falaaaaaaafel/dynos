#!/usr/bin/env python3
"""The list for the bar out of that of the island (DynoShell, components/data/EmojiData.js), which has it from Unicode's emoji-test.txt:
one group a line, in the same order. Skin tones are left out, they would be half of it. python3 emoji.py EmojiData.js > src/emoji.txt"""
import json, re, sys
text = open(sys.argv[1], encoding="utf-8").read()
part = lambda name: json.JSONDecoder().raw_decode(text, text.index("[", text.index(f"var {name} =")))[0]
all_, tone = part("emojis"), re.compile("[\U0001F3FB-\U0001F3FF]")
for group in part("groups"):
    print(" ".join(e["emoji"] for e in all_ if e["group"] == group and not (len(e["emoji"]) > 1 and tone.search(e["emoji"])) and not tone.fullmatch(e["emoji"])))
