#!/usr/bin/env bash
# Baut auf dem Mac das AppImage fuer Linux und das Steam Deck: dist/MsPacMan-Linux-x86_64.AppImage
set -euo pipefail
cd "$(dirname "$0")/.."
IMG=mspacman-appimage
container system status >/dev/null 2>&1 || container system start --enable-kernel-install
container image inspect $IMG >/dev/null 2>&1 || container build -t $IMG --arch arm64 -c 6 -m 6G -f container/Containerfile container
mkdir -p build-linux
container run --rm --arch arm64 -c 6 -m 7G -v "$PWD:/src" $IMG bash /src/container/build.sh
