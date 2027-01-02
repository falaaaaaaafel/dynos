#!/usr/bin/env bash
# Tests of the desktop's parts that need no Linux: physics, corners, liquid glass, and that every scene draws without a warning.
# Usage: DYNOSHELL=folder of its repo [PYTHON=python with PySide6] [HYPRLAND=its source] [LUA=lua] run.sh [folder for the pictures]
set -u
cd -- "$(dirname -- "$0")" || exit 1
py=${PYTHON:-python3}; out=${1:-$(mktemp -d)}; mkdir -p "$out"; bad=0
one() { "$py" "$@" > "$out/$name.log" 2>&1 || touch "$out/$name.failed"; }
rm -f "$out"/*.failed
export QML_DISK_CACHE_PATH="$out/qmlcache"   # what is tested lies elsewhere each time: 1.6 GB in ~/.cache after a day
name=apps one apps_test.py & name=horizon one horizon_test.py & name=dock one dock_test.py & name=dock-laws one dock_laws_test.py & name=previews one previews_test.py & name=panels one panels_test.py &
name=mission one mission_test.py &
name=bar one bar_test.py ${DYNOSHELL:+"$DYNOSHELL"} &
name=syntax one syntax_test.py ${DYNOSHELL:+"$DYNOSHELL"} & name=newton one newton_test.py & name=beat one beat_test.py & name=corner one corner_test.py & name=morph one morph_test.py & name=press one press_test.py & name=names one names_test.py & name=stack one stack_test.py & name=folder one folder_test.py & name=facts one facts_test.py & name=ground one ground_test.py & name=ground-hand one ground_hand_test.py & name=ground-light one ground_light_test.py & name=ground-gone one ground_gone_test.py & name=rest one rest_test.py & name=rest-apps one rest_apps_test.py & name=reopen one reopen_test.py & name=stacks one stacks_test.py & name=permission one permission_test.py & name=share one share_test.py & name=send one send_test.py & name=menus one menus_test.py & name=menus-of-windows one menus_of_windows_test.py & name=menu-pointer one menu_pointer_test.py & name=sums one ../../packages/apps/sigma/tests/sum_test.py & name=shortcuts one shortcuts_test.py & name=sun one sun_test.py &
name=glass one show.py scenes/GlassProof.qml "$out/GlassProof" 0.6 && [[ ! -e $out/glass.failed ]] && name=glass-proof one glass_test.py "$out/GlassProof-0.60.png" &
[[ -n ${DYNOSHELL:-} ]] && name=island one island_test.py "$DYNOSHELL" "$py" &
[[ -n ${DYNOSHELL:-} ]] && name=island_motion one island_motion_test.py "$DYNOSHELL" "$py" &
[[ -n ${DYNOSHELL:-} ]] && name=keys one keys_test.py "$DYNOSHELL" &
[[ -n ${DYNOSHELL:-} ]] && name=app-menus one app_menus_test.py "$DYNOSHELL" &
[[ -n ${DYNOSHELL:-} ]] && name=updates one updates_test.py "$DYNOSHELL" &
[[ -n ${DYNOSHELL:-} && -n ${LUA:-$(command -v lua)} ]] && name=compositor-settings one compositor_test.py "$DYNOSHELL" &
[[ -n ${DYNOSHELL:-} ]] && name=string one string_test.py "$DYNOSHELL" &
[[ -n ${DYNOSHELL:-} ]] && name=edge one edge_test.py "$DYNOSHELL" "$py" &
[[ -n ${DYNOSHELL:-} ]] && name=menu-link one menu_link_test.py "$DYNOSHELL" &
[[ -n ${DYNOSHELL:-} ]] && name=dynio one dynio_test.py "$DYNOSHELL" &
[[ -n ${DYNOSHELL:-} ]] && name=types one types_test.py "$DYNOSHELL" &
[[ -n ${DYNOSHELL:-} ]] && name=scale one scale_test.py "$DYNOSHELL" &
[[ -n ${DYNOSHELL:-} ]] && name=name one name_test.py "$DYNOSHELL" &
[[ -n ${HYPRLAND:-} ]] && name=room one ../../packages/hyprland/tests/room_shader_test.py "$HYPRLAND/src/render/shaders/glsl" "$out/room.png" &
[[ -n ${HYPRLAND:-} ]] && name=compositor-glass one ../../packages/hyprland/tests/glass_shader_test.py "$HYPRLAND/src/render/shaders/glsl" "$out/compositor-glass.png" &
wait
for s in scenes/*.qml; do n=$(basename "$s" .qml); [[ $n == GlassProof ]] && continue; name=$n one show.py "$s" "$out/$n" 0.5 2 & (( $(jobs -r | wc -l) >= 4 )) && wait -n 2>/dev/null; done
wait
for f in "$out"/*.log; do n=$(basename "$f" .log); if [[ -e $out/$n.failed ]]; then echo "FAILED $n"; grep -E 'FAILED|WARNING|Error' "$f" | sort -u | head -5; bad=1; else echo "OK     $n"; fi; done
exit $bad
