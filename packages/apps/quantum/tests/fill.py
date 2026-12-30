# Fills the whole screen with other letters in other colours, 200 times: the most that a page can have to do.
import os, random, sys
cols, rows = os.get_terminal_size()
letters = [chr(c) for c in range(33, 127)]
pages = ["\x1b[H" + "\r\n".join("".join(f"\x1b[38;5;{random.randrange(16, 256)};48;5;{random.randrange(16, 256)}m{random.choice(letters)}" for _ in range(cols)) for _ in range(rows)) for _ in range(8)]
for i in range(200): sys.stdout.write("\x1b[?2026h" + pages[i % 8] + "\x1b[?2026l"); sys.stdout.flush()
print(f"\x1b[m\x1b[2J\x1b[H{cols} × {rows}")
