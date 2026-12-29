#!/usr/bin/env bash
# Fetches dreamcomp and TinyCC at pinned commits and applies the patches from patches/. Run once, before building.
set -euo pipefail
cd "$(dirname "$0")/.."
commit=7b1ed596a0d3b23c616ef621de9981a12bad1d18
[ ! -e dreamcomp ] || { echo "dreamcomp/ already exists" >&2; exit 1; }
git clone -b linux-ecco https://github.com/cherryduck/dreamcomp dreamcomp
cd dreamcomp
git checkout -q -B mspacman "$commit"
git -c user.name=mspacman-recomp -c user.email=mspacman-recomp@example.invalid am -q ../patches/*.patch
git submodule update --init --recursive
# TinyCC, the small C compiler built into the program: it turns the translated game into machine code at start.
tcc=engine/third_party/tinycc
git init -q $tcc
git -C $tcc fetch -q --depth 1 https://github.com/TinyCC/tinycc.git 09f3b967f6969f646cabadce6b8ce7807939023a
git -C $tcc checkout -q FETCH_HEAD
git -C $tcc apply ../../jit/tinycc.patch   # keeps the game's registers and memory at hand: far fewer instructions
# Its own build turns its built-in definitions into C strings with this small tool.
cc -w -DC2STR -o $tcc/c2str.exe $tcc/conftest.c
$tcc/c2str.exe $tcc/include/tccdefs.h $tcc/tccdefs_.h
: > $tcc/config.h   # normally written by configure; engine/jit/CMakeLists.txt sets the values
# dcdisc reads .chd images through a shared libchdr
cmake -S engine/third_party/libchdr -B engine/third_party/libchdr/build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_SHARED_LIBS=ON -DINSTALL_STATIC_LIBS=OFF -DWITH_SYSTEM_ZLIB=OFF > /dev/null
cmake --build engine/third_party/libchdr/build > /dev/null
echo "done; next: scripts/build-mac.sh, scripts/build-linux.sh or scripts/build-windows.sh"
