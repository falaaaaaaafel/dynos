#!/bin/bash
# Compiles the shaders of the desktop and of its apps for Qt. Run after a change in look/*.frag, liquidglass.glsl or packages/apps/common/cut.*. Needs qsb (qt6-shadertools).
set -e
root=$(cd "$(dirname "$0")/.." && pwd); look=$root/profile/airootfs/usr/share/dynos/shell/look
qsb=${QSB:-$(command -v qsb || echo /usr/lib/qt6/bin/qsb)}
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
cp "$look"/*.frag "$root/packages/hyprland/dynos/liquidglass.glsl" "$work"
for f in "$work"/*.frag; do "$qsb" --glsl "300 es,150" -o "$look/$(basename "$f").qsb" "$f"; done
apps=$root/packages/apps/common
"$qsb" --glsl "300 es,150" -o "$apps/cut.frag.qsb" "$apps/cut.frag"
"$qsb" --glsl "300 es,150" -b -o "$apps/cut.vert.qsb" "$apps/cut.vert" # the scene graph draws many things at once: -b makes room for that
