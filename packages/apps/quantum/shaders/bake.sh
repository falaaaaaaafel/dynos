#!/usr/bin/env bash
# Compiles the shaders of Quantum for Qt into qml/. Run after a change. Needs qsb (qt6-shadertools).
# No GLSL 440: a program of it does not link with the vertex shader that Qt has for a ShaderEffect.
set -eu
cd -- "$(dirname -- "$0")"
qsb=${QSB:-$(command -v qsb || echo /usr/lib/qt6/bin/qsb)}
for shader in *.vert *.frag; do
    batch=(); [[ $shader == *.vert ]] && batch=(-b) # what a vertex shader needs in a scene graph
    "$qsb" ${batch[@]+"${batch[@]}"} --glsl "300 es,150" -o "../qml/$shader.qsb" "$shader"
done
