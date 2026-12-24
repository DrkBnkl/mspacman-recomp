#!/usr/bin/env bash
# Unpacks your own disc image (USA, T1404N) to game/extracted/.   scripts/extract-disc.sh IMAGE.chd
set -euo pipefail
[ $# -eq 1 ] || { echo "usage: scripts/extract-disc.sh IMAGE.chd" >&2; exit 2; }
disc=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
cd "$(dirname "$0")/.."
lib=$(find dreamcomp/engine/third_party/libchdr/build -name 'libchdr*.dylib' -o -name 'libchdr.so*' | head -1)
[ -n "$lib" ] || { echo "run scripts/setup-engine.sh first" >&2; exit 1; }
DCDISC_LIBCHDR="$PWD/$lib" python3 dreamcomp/tools/dc.py setup . --disc "$disc"
