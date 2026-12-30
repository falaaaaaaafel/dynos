#!/usr/bin/env bash
# Does to an Arch container what dynOS does to its apps (build-iso.sh, and the hooks of pacman after it).   usage: dress.sh PROJECT
set -uo pipefail
root=$1; new=$root/profile/airootfs
cp -r "$new/usr/share/dynos/." /usr/share/dynos/ 2>/dev/null || { mkdir -p /usr/share/dynos; cp -r "$new/usr/share/dynos/." /usr/share/dynos/; }
cp -r "$new/usr/local/." /usr/local/; chmod 755 /usr/local/lib/dynos/*; cp -r "$new/etc/fonts/." /etc/fonts/
for app in firefox thunderbird chromium; do [[ -d $new/usr/lib/$app ]] && mkdir -p "/usr/lib/$app" && cp -r "$new/usr/lib/$app/." "/usr/lib/$app/"; done
python3 "$root/build/make-labels.py" /; python3 "$root/build/make-extension.py" /
# The plug-in for Qt, as packages/apps/CMakeLists.txt builds it
b=$(mktemp -d); k=$root/packages/apps/keys; /usr/lib/qt6/moc $(pkg-config --cflags-only-I Qt6Gui) -I"$k" "$k/keys.cpp" -o "$b/keys.moc"
{ echo '<RCC><qresource prefix="/dynos">'; for f in "$k"/look/*.svg "$k/look/look.qss"; do echo "<file alias=\"$(basename "$f")\">$f</file>"; done; echo '</qresource></RCC>'; } > "$b/look.qrc"
/usr/lib/qt6/rcc -name dynos-look "$b/look.qrc" -o "$b/look.cpp"; mkdir -p /usr/lib/qt6/plugins/generic
g++ -std=c++20 -O1 -shared -fPIC -I"$b" -I"$k" $(pkg-config --cflags Qt6Gui) "$k/keys.cpp" "$b/look.cpp" -o /usr/lib/qt6/plugins/generic/libdynos-keys.so $(pkg-config --libs Qt6Gui)
g++ -std=c++20 -fPIC $(pkg-config --cflags Qt6Gui) "$k/test.cpp" -o "$b/test" $(pkg-config --libs Qt6Gui) && "$b/test"
time /usr/local/lib/dynos/sign-keys --all
/usr/local/lib/dynos/label-keys
cp "$new"/usr/share/glib-2.0/schemas/*.override /usr/share/glib-2.0/schemas/; glib-compile-schemas /usr/share/glib-2.0/schemas    # the font of GTK apps
fc-cache -r; for font in Inter sans-serif monospace system-ui; do echo "$font is $(fc-match "$font" file family)"; done
