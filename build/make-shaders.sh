#!/bin/bash
# Compiles the shaders of the desktop for Qt. Run after a change in look/*.frag or liquidglass.glsl. Needs qsb (qt6-shadertools).
set -e
root=$(cd "$(dirname "$0")/.." && pwd); look=$root/profile/airootfs/usr/share/dynos/shell/look
qsb=${QSB:-$(command -v qsb || echo /usr/lib/qt6/bin/qsb)}
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
cp "$look"/*.frag "$root/packages/hyprland/dynos/liquidglass.glsl" "$work"
for f in "$work"/*.frag; do "$qsb" --glsl "300 es,320 es,150,440" -o "$look/$(basename "$f").qsb" "$f"; done
