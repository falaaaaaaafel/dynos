#!/bin/bash
# Fetches the image of Arch that every job works in. Docker Hub fails now and then (502, or too many requests), so the two other
# places where Arch publishes the same image are asked too. Whatever answers is called archlinux:latest afterwards.
for try in 1 2 3 4; do
    for from in archlinux:latest ghcr.io/archlinux/archlinux:latest quay.io/archlinux/archlinux:latest; do
        if timeout 300 docker pull -q "$from"; then docker tag "$from" archlinux:latest && echo "Arch comes from $from" && exit 0; fi
    done
    sleep $((try * 15))
done
echo "No place gave the image of Arch." >&2; exit 1
