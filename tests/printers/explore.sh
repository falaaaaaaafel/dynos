#!/usr/bin/env bash
# Temporary: builds packages/printing and shows what came out. Not kept.
set -uo pipefail
out=$1; root=/dynos; mkdir -p "$out"; export LC_ALL=C.UTF-8
pacman -Syu --noconfirm --needed base-devel git python > "$out/pacman.log" 2>&1
mkdir -p /tmp/pk; TRIAL=1 bash "$root/build/build-packages.sh" /tmp/pk printing > "$out/build.log" 2>&1; status=$?; echo "build: $status"; tail -40 "$out/build.log"
cp /tmp/pk/*.zst "$out/" 2>/dev/null && tar -tvf /tmp/pk/*.zst > "$out/package-files.txt"
b=$(ls -d /home/builder/package.*/ | head -1); cd "$b" && { sha256sum ./*.tar.* > "$out/sums.txt"; cp src/*.log src/drivers.txt src/foomatic.log "$out/" 2>/dev/null; find src/ppd -type f | sed 's#/[^/]*$##' | sort | uniq -c > "$out/ppd-count.txt"; }
chmod -R a+rX "$out"; exit $status
