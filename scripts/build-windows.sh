#!/usr/bin/env bash
# Baut auf dem Mac die Windows-Version (x86-64) nach dist/mspacman-windows/.
set -euo pipefail
cd "$(dirname "$0")/.."
container system status >/dev/null 2>&1 || container system start --enable-kernel-install
IMG=recomp-windows
container image inspect $IMG >/dev/null 2>&1 || container build -t $IMG --arch arm64 -c 4 -m 4G -f container/Containerfile.windows container
container run --rm --arch arm64 -c 5 -m 7G -v "$PWD:/src" $IMG bash /src/container/build-windows.sh
if find dist/mspacman-windows -iname '*.chd' -o -iname '1ST_READ*' | grep -q .; then echo "Spieldaten im Paket!" >&2; exit 1; fi
