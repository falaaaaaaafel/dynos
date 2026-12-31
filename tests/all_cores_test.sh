#!/bin/bash
# The guard of the cores after sleep, on a folder that behaves like the kernel: it refuses for a while.
set -eu
script=$(dirname "$(realpath "$0")")/../profile/airootfs/usr/local/lib/dynos/all-cores
box=$(mktemp -d); trap 'rm -rf "$box"' EXIT
mkdir "$box"/cpu{0..7} "$box/cpufreq"
for i in {1..7}; do echo 0 > "$box/cpu$i/online"; done
chmod 444 "$box"/cpu[1-7]/online                      # hotplug is not allowed yet
( sleep 1; chmod 644 "$box"/cpu[1-7]/online ) &
DYNOS_CPUS=$box "$script"
[[ $(cat "$box"/cpu[1-7]/online | tr -d '\n') == 1111111 ]] || { echo "cores are off"; exit 1; }
echo 0 > "$box/cpu3/online"; chmod 444 "$box/cpu3/online"
if DYNOS_CPUS=$box DYNOS_TRIES=2 "$script" 2> "$box/said"; then echo "said nothing about a dead core"; exit 1; fi
grep -q "still off: 1" "$box/said"
echo "all cores: passed"
