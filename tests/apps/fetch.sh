#!/usr/bin/env bash
# fetch.sh PART TO SHARE: the files that tests/apps/PART.sh opens, and the large part that dynos-app would fetch for them, before
# the virtual machine starts: its network is slow. PART.sh looks at the sums.
set -u
part=$1 to=$2 share=$3 here=$(cd -- "$(dirname -- "$0")" && pwd); mkdir -p "$to/cache"
get() { curl -fsSL --retry 4 --retry-all-errors -m 900 -o "$to/$3" "$1" || { echo "not fetched: $1"; rm -f "$to/$3"; }; }
eval "$(grep -E '^(GH=|FD=|get )' "$here/$part.sh")"
[[ $part != mac ]] || while read -r name sum address; do [[ -n $name && $name != \#* ]] && get "$address" "$sum" "$name.${address##*.}"; done < "$here/mac-apps.txt"
python3 -I - "$share/$part.json" <<'PY' | while read -r address name; do get "$address" - "cache/$name"; done
import json, pathlib, sys, urllib.request
file = pathlib.Path(sys.argv[1])
parts = json.loads(file.read_text()) if file.exists() else {}
for p in parts.get("darling", []) + [parts[k] for k in ("runtime", "java") if k in parts]:
    print(p["url"], urllib.request.url2pathname(pathlib.Path(p["url"]).name).replace("/", "-"))
PY
if [[ $part == mac ]]; then     # packages/mac, which an older image does not have
    ! command -v pacman >/dev/null || pacman -S --noconfirm --needed clang lld llvm >/dev/null 2>&1
    bash "$here/../../packages/mac/build.sh" "$to/more" || { echo "packages/mac could not be built"; rm -rf "$to/more"; }
fi
du -sm "$to"
