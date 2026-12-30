#!/usr/bin/env bash
# Puts DynoShell into /usr/share/dynos: the whole of it, changed where dynOS needs it (packages/dynoshell), and the parts
# that the desktop of dynOS uses too: the shape of its surfaces, its icons.
# Usage: desktop-parts.sh DYNOSHELL_CHECKOUT USR_SHARE_DYNOS
set -Eeuo pipefail
patches=$(cd -- "$(dirname -- "$0")/../packages/dynoshell" && pwd); to=$2
mkdir -p "$to/dynoshell"
git -C "$1" archive HEAD | tar -xf - -C "$to/dynoshell"
for p in "$patches"/*.patch; do patch -s -p1 -d "$to/dynoshell" -i "$p"; done
for part in components/theme components/layout components/data assets/ui-shaders assets/icon-styles assets/icons; do
    mkdir -p "$to/shell/dynoshell/$(dirname "$part")"
    cp -r "$to/dynoshell/$part" "$to/shell/dynoshell/$(dirname "$part")/"
done
