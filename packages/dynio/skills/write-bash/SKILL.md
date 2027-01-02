---
name: write-bash
description: Writes a bash script from a description.
words: write/make/create/generate/tulis/tuliskan/buat/buatkan/buatin/bikin/bikinkan/bikinin bash/shell script/skrip, write/make/create/generate/tulis/tuliskan/buat/buatkan/buatin/bikin/bikinkan/bikinin script/skrip bash/shell, write/make/create/generate/tulis/tuliskan/buat/buatkan/buatin/bikin/bikinkan/bikinin script/skrip, write/make/create * script, bash/shell script/skrip, script/skrip bash/shell, script/skrip that/which/to/untuk/yang
gives: code
most: 900
---
Write one bash script that does what is asked, for Linux.

Rules:
- First line `#!/usr/bin/env bash`, second line `set -euo pipefail`.
- Put every variable in double quotes: "$file".
- Loop over files with a glob, never over the output of ls.
- Check the arguments. If one is missing, print how to use the script to stderr and exit 1.
- Move files to the trash with `gio trash`; do not delete them.
- No sudo, unless it is asked for.
- One short comment above each step.

Example, "make every photo in a folder smaller":
```bash
#!/usr/bin/env bash
set -euo pipefail
folder="${1:?Usage: smaller FOLDER}"
mkdir -p "$folder/small"
# A copy of each photo, at most 1600 wide
for photo in "$folder"/*.jpg; do
    [ -e "$photo" ] || continue
    magick "$photo" -resize '1600x>' "$folder/small/$(basename "$photo")"
done
```
