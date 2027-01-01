#!/usr/bin/env bash
# Baut eboot.bin fuer die PS4. Laeuft im Container (ps4/README.md); /src ist dieses Projekt, /root das Volume mit ps4-kit.
set -euo pipefail
export HOME=/root JOBS="${JOBS:-6}"; source "$HOME/ps4-kit/toolchain/env.sh"
B=/root/recomp/mspacman; mkdir -p "$B"
bash /src/ps4/sdl3/build.sh "${SDL_ARCHIVE:-/src/work/ps4/dl/SDL3-3.4.18.tar.gz}" /root/recomp/sdl3-build /root/recomp/sdl3
# Der Uebersetzer laeuft beim Bauen, also fuer diesen Rechner.
if [ ! -x "$B/host/dream-translate" ] || [ -n "$(find /src/dreamcomp/engine/translator -newer "$B/host/dream-translate" -type f | head -1)" ]; then
  env -u CFLAGS -u CXXFLAGS -u LDFLAGS cmake -S /src/dreamcomp/engine -B "$B/host-build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang-21 \
    -DCMAKE_CXX_COMPILER=clang++-21 -DDREAM_RENDERER=OFF -DDREAM_BUILD_TESTS=OFF -DDREAM_WERROR=OFF > "$B/host.log" 2>&1 || { tail -30 "$B/host.log"; exit 1; }
  cmake --build "$B/host-build" -j"$JOBS" --target dream-translate >> "$B/host.log" 2>&1 || { grep -A5 error "$B/host.log" | head -40; exit 1; }
  mkdir -p "$B/host"; cp "$(find "$B/host-build" -name dream-translate -type f | head -1)" "$B/host/dream-translate"
fi

ps4_cmake -S /src/ps4 -B "$B/b" -G Ninja -DSDL3_DIR=/root/recomp/sdl3/lib/cmake/SDL3 -DDREAM_TRANSLATE_EXECUTABLE="$B/host/dream-translate" \
  -DDREAM_GEN_SHARDS=8 > "$B/configure.log" 2>&1 || { tail -40 "$B/configure.log"; exit 1; }
grep -E 'dream::|dreamcomp:|Warning' "$B/configure.log" || true
ninja -C "$B/b" -j"$JOBS" -k 20 mspacman_boot_eboot > "$B/build.log" 2>&1 || { grep -E 'error|undefined|FAILED' "$B/build.log" | sort | uniq -c | sort -rn | head -60; exit 1; }
ls -la "$B/b/mspacman_boot_eboot/"
