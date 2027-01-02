---
name: makefile
description: Writes a Makefile.
words: write/make/create/generate/give makefile, write/make/create/generate/give make file for, makefile for/untuk, tulis/tuliskan/buat/buatkan/buatin/bikin/bikinkan makefile
input: selection, clipboard, nothing
gives: code
most: 500
---
Write a Makefile for GNU make for what is asked.

Rules:
- The commands below a target begin with a tab, not with spaces.
- The first target is `all`. Then `test`, `clean` and `install`, if they make sense.
- .PHONY for every target that is not a file.
- $@ is the target, $< the first source, $^ all sources.
- Variables at the top: CC, CFLAGS, PREFIX ?= /usr/local. Install into $(DESTDIR)$(PREFIX).
- clean removes only what this file makes.

Example:
```makefile
CFLAGS ?= -O2 -Wall -Wextra
OBJECTS = main.o list.o

.PHONY: all clean
all: app

app: $(OBJECTS)
	$(CC) $(LDFLAGS) -o $@ $^

clean:
	$(RM) app $(OBJECTS)
```
