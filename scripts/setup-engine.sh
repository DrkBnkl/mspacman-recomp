#!/usr/bin/env bash
# Fetches dreamcomp at the pinned commit and applies the patches from patches/. Run once, before building.
set -euo pipefail
cd "$(dirname "$0")/.."
commit=7b1ed596a0d3b23c616ef621de9981a12bad1d18
[ ! -e dreamcomp ] || { echo "dreamcomp/ already exists" >&2; exit 1; }
git clone -b linux-ecco https://github.com/cherryduck/dreamcomp dreamcomp
cd dreamcomp
git checkout -q -B mspacman "$commit"
git -c user.name=mspacman-recomp -c user.email=mspacman-recomp@example.invalid am -q ../patches/*.patch
git submodule update --init --recursive
# dcdisc reads .chd images through a shared libchdr
cmake -S engine/third_party/libchdr -B engine/third_party/libchdr/build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_SHARED_LIBS=ON -DINSTALL_STATIC_LIBS=OFF -DWITH_SYSTEM_ZLIB=OFF > /dev/null
cmake --build engine/third_party/libchdr/build > /dev/null
echo "done; next: scripts/extract-disc.sh IMAGE.chd"
