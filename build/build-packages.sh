#!/usr/bin/env bash
# Builds the packages in packages/ that are not there yet. Must run as root on Arch Linux.
# Usage: build/build-packages.sh FOLDER [PACKAGE...]
#   PREBUILT=dir   take finished packages from there instead (the CI builds hyprland, the apps and Dynio in jobs of their own)
#   CCACHE_DIR=dir keep what was compiled for the next time
set -Eeuo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd); to=$(realpath "$1"); shift
[[ $# -gt 0 ]] || set -- libinput aquamarine hyprland quickshell uxplay phoneuse binder_linux-dkms wifi-awdl touchid t2smp quickshare localsend windows mac apps dynio printing touchbar horizon
id builder >/dev/null 2>&1 || useradd -m builder
echo 'builder ALL=(root) NOPASSWD: /usr/bin/pacman' > /etc/sudoers.d/builder
stamp=$(date -u +%Y%m%d%H%M)
for d in "$@"; do
    if ready=$(compgen -G "${PREBUILT:-/nowhere}/$d-*.pkg.tar.zst" || compgen -G "${PREBUILT:-/nowhere}/dynos-$d-*.pkg.tar.zst"); then cp $ready "$to/"; echo "PACKAGE ready: $d"; continue; fi
    b=$(mktemp -d /home/builder/package.XXXX); cp -r "$root/packages/$d/." "$b/"
    [[ $d == hyprland ]] && cp "$root/profile/airootfs/usr/share/dynos/keys.conf" "$b/"
    [[ $d == apps ]] && cp -r "$root/profile/airootfs/usr/share/dynos/shell" "$b/shell"   # their windows are tested with it
    [[ $d == touchbar ]] && cp "$root/profile/airootfs/usr/share/dynos/shell/look/glyphs.js" "$b/"
    # pacman compares numbers, not contents: what is built again gets a higher one, or no Update would bring it. 6.11 becomes 6.202612311030.
    sed -i -E "s/^pkgrel=([0-9]+).*/pkgrel=\\1.$stamp/" "$b/PKGBUILD"; grep -q "^pkgrel=[0-9]*\.$stamp$" "$b/PKGBUILD"
    chown -R builder: "$b"
    options=(-d --noconfirm); case $d in libinput|aquamarine|hyprland|quickshell|uxplay|touchid|quickshare|localsend|apps|dynio|printing|touchbar|horizon) options=(-s --noconfirm);; esac   # the others are not compiled
    [[ $d != windows ]] || pacman -S --noconfirm --needed mingw-w64-gcc >/dev/null   # these two are compiled for other systems
    [[ $d != mac ]] || pacman -S --noconfirm --needed clang lld llvm >/dev/null
    if [[ -n ${CCACHE_DIR:-} ]]; then pacman -S --noconfirm --needed ccache; mkdir -p "$CCACHE_DIR"; chown -R builder: "$CCACHE_DIR"; fi
    ( cd "$b" && sudo -u builder env ${CCACHE_DIR:+CCACHE_DIR="$CCACHE_DIR" CCACHE_MAXSIZE=2G CCACHE_SLOPPINESS=pch_defines,time_macros,include_file_mtime,include_file_ctime CCACHE_NOHASHDIR=1 CCACHE_BASEDIR="$b"} MAKEFLAGS="-j$(nproc)" ${TRIAL:+TRIAL=1} makepkg "${options[@]}" )
    cp "$b"/*.pkg.tar.zst "$to/"; echo "PACKAGE built: $d"
done
