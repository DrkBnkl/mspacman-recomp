#!/usr/bin/env bash
# Baut auf dem Mac die Steam-Deck-Version nach dist/mspacman-deck/.
set -euo pipefail
cd "$(dirname "$0")/.."
container system status >/dev/null 2>&1 || container system start --enable-kernel-install
container image inspect mspacman-build >/dev/null 2>&1 || \
  container build -t mspacman-build --arch arm64 -c 6 -m 6G -f container/Containerfile container
mkdir -p build-deck
container run --rm --arch arm64 -c 6 -m 7G -v "$PWD:/src" mspacman-build bash /src/container/build.sh
