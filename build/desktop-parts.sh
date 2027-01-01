#!/usr/bin/env bash
# Puts DynoShell into /usr/share/dynos: the whole of it, changed where dynOS needs it (packages/dynoshell), and the parts
# that the desktop of dynOS uses too: the shape of its surfaces, its icons.
# Usage: desktop-parts.sh DYNOSHELL_CHECKOUT USR_SHARE_DYNOS
set -Eeuo pipefail
patches=$(cd -- "$(dirname -- "$0")/../packages/dynoshell" && pwd); to=$2
mkdir -p "$to/dynoshell"
git -C "$1" archive HEAD | tar -xf - -C "$to/dynoshell"
for p in "$patches"/*.patch; do patch -s -E -p1 --no-backup-if-mismatch -d "$to/dynoshell" -i "$p"; done
cp "$patches/corner.frag.qsb" "$to/dynoshell/assets/ui-shaders/"    # made from corner.frag of yield.patch (scripts/build-shaders.sh there): a patch holds no such file
cp "$patches/../../profile/airootfs/usr/share/dynos/shell/look"/{EdgeBlur.qml,EdgeFade.js,edge.frag,edge.frag.qsb} "$to/dynoshell/components/layout/"    # the edge of a list is one for both
cp "$patches/../../profile/airootfs/usr/share/dynos/shell/physics"/{Body.qml,Beat.qml,Beat.js,Pulse.qml,Newton.js,Morph.js,Morph.qml} "$to/dynoshell/components/layout/"    # and so is the way things move
cp "$patches/../../profile/airootfs/usr/share/dynos/shell/panels/Facts.js" "$to/dynoshell/components/data/"    # About This Mac and Constants name a Mac alike
python3 "$patches/../../build/name-shell.py" "$to/dynoshell"    # the words that people read
rm "$to/dynoshell/scripts/dynoshell-update"        # it would put the plain DynoShell in its place; dynos-update does the work
( cd "$to/dynoshell" && find . -type f ! -name .dynos-build -exec sha256sum {} + | LC_ALL=C sort | sha256sum | cut -c1-16 ) > "$to/dynoshell/.dynos-build"
for part in components/theme components/layout components/data assets/ui-shaders assets/icon-styles assets/icons; do
    mkdir -p "$to/shell/dynoshell/$(dirname "$part")"
    cp -r "$to/dynoshell/$part" "$to/shell/dynoshell/$(dirname "$part")/"
done
