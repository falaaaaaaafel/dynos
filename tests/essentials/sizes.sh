#!/usr/bin/env bash
# What the apps under "What a new Mac has too" (profile/packages-common.txt) weigh, each and together, with what they bring along that the
# image does not have yet. Downloads nothing but the lists of packages.   docker run --rm -v "$PWD:/dynos" archlinux:latest bash /dynos/tests/essentials/sizes.sh
set -uo pipefail
root=$(cd -- "$(dirname -- "$0")/../.." && pwd); db=$(mktemp -d); chmod 755 "$db"; export LC_ALL=C
printf '[multilib]\nInclude = /etc/pacman.d/mirrorlist\n' >> /etc/pacman.conf; pacman -Sy --dbpath "$db" > /dev/null || exit 1
names() { grep -vE '^\s*(#|$)' | awk '{print $1}'; }
apps=$(sed -n '/^# What a new Mac has too/,/^#/p' "$root/profile/packages-common.txt" | names)
rest=$(names < "$root/profile/packages-common.txt" | grep -vxF "$apps"); ours=$(for f in "$root"/packages/{apps,dynio}/PKGBUILD; do ( . "$f"; printf '%s\n' "${depends[@]}" ); done | sed 's/[<>=].*//')
have=(); for p in $rest $ours; do pacman -Sp --dbpath "$db" --print-format %n "$p" > /dev/null 2>&1 && have+=("$p"); done     # not those that dynOS builds itself
all() { pacman -Sp --dbpath "$db" --noconfirm --print-format %n "$@" 2>/dev/null | sort -u; }
size() { (($#)) || { echo 0; return; }; pacman -Si --dbpath "$db" "$@" | awk -F' : ' '/^Installed Size/{split($2,a," "); s+=a[1]*(a[2]=="GiB"?1024:a[2]=="KiB"?1/1024:a[2]=="B"?1/1048576:1)} END{printf "%.1f", s}'; }
all "${have[@]}" > "$db/image"; echo "$(wc -l < "$db/image") packages without them, $(size $(< "$db/image")) MB"
for p in $apps together; do
    [[ $p == together ]] && add=$apps || add=$p
    all "${have[@]}" $add > "$db/with"; new=$(comm -13 "$db/image" "$db/with"); echo "SIZE $p: $(size $add) MB itself, $(size $new) MB with what is new: $(echo $new)"
done
grep -xE 'gst-(libav|plugins-(good|bad|ugly))|libheif|kimageformats|geoclue|gnome-online-accounts|localsearch|tinysparql|evolution-data-server' "$db/with" | xargs echo "in the image then:"
