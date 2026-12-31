#!/usr/bin/env bash
# Builds the packages of the apps that are named. Must run as root on Arch Linux; it needs the network, about 25 GB of disk per app
# and one to two hours per app on four cores.
# Usage: packages/crafts/build.sh FOLDER APP...      APP: theorem tensor parallax chroma momentum vector kinetic
# FOLDER gets the packages, and FOLDER/cli the command-line programs that the tests work with.
#   CARGO_HOME=dir   keep what was downloaded for the next time
#   SCCACHE_DIR=dir  keep what was compiled for the next time
set -Eeuo pipefail
here=$(cd -- "$(dirname -- "$0")" && pwd); mkdir -p "$1"; to=$(realpath "$1"); shift
id builder >/dev/null 2>&1 || useradd -m builder
echo 'builder ALL=(root) NOPASSWD: /usr/bin/pacman' > /etc/sudoers.d/builder
keep=()
if [[ -n ${CARGO_HOME:-} ]]; then mkdir -p "$CARGO_HOME"; chown -R builder: "$CARGO_HOME"; keep+=("CARGO_HOME=$CARGO_HOME"); fi
if [[ -n ${SCCACHE_DIR:-} ]]; then
    pacman -S --noconfirm --needed sccache
    mkdir -p "$SCCACHE_DIR"; chown -R builder: "$SCCACHE_DIR"
    keep+=("SCCACHE_DIR=$SCCACHE_DIR" "SCCACHE_CACHE_SIZE=${SCCACHE_CACHE_SIZE:-700M}" RUSTC_WRAPPER=sccache)
fi
stamp=$(date -u +%Y%m%d%H%M)
for app in "$@"; do
    # Always the same folder: paths are part of what sccache compares.
    b=/home/builder/crafts/$app; rm -rf "$b"; mkdir -p "$b"
    # The icons are finished files; make.py needs the plate of packages/apps and is not run here.
    cp -r "$here/." "$b/"
    # As in build/build-packages.sh: what is built again gets a higher number, or no update would bring it.
    sed -i -E "s/^pkgrel=([0-9]+).*/pkgrel=\\1.$stamp/" "$b/PKGBUILD"; grep -q "^pkgrel=[0-9]*\.$stamp$" "$b/PKGBUILD"
    chown -R builder: /home/builder/crafts
    ( cd "$b" && sudo -u builder env CRAFT="$app" "${keep[@]}" makepkg -s --noconfirm )
    cp "$b"/*.pkg.tar.zst "$to/"
    mkdir -p "$to/cli"; find "$b/src/work/app/target/release" -maxdepth 1 -name '*-cli' -type f -exec cp -t "$to/cli/" {} +
    [[ -n ${KEEP_WORK:-} ]] || rm -rf "$b"
    echo "PACKAGE built: $app"
done
