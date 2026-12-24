#!/usr/bin/env bash
# Laeuft im Container (scripts/build-deck.sh ruft es auf). /src ist das Projekt.
set -euo pipefail
B=/src/build-deck
cmake -S /src/dreamcomp/engine -B $B/host -G Ninja -DCMAKE_BUILD_TYPE=Release -DDREAM_RENDERER=OFF \
  -DDREAM_BUILD_TESTS=OFF -DDREAM_WERROR=OFF > $B-host.log 2>&1 || { tail -30 $B-host.log; exit 1; }
T=$(ninja -C $B/host -t targets all | sed -n 's/^\(.*dream-translate\): .*EXECUTABLE.*/\1/p' | head -1)
cmake --build $B/host --target "$T" >> $B-host.log 2>&1 || { tail -30 $B-host.log; exit 1; }
cmake -S /src -B $B/target -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=/src/container/amd64.cmake -DDREAM_TRANSLATE_EXECUTABLE=$B/host/$T \
  -DDREAM_RENDERER=ON -DDREAM_WERROR=OFF -DDREAM_BUILD_TESTS=OFF -DDREAM_DEV_INTERPRETER=ON \
  -DDREAM_GEN_SHARDS=8 -DCMAKE_CXX_FLAGS="-march=x86-64-v3" -DCMAKE_C_FLAGS="-march=x86-64-v3" \
  -DCMAKE_EXE_LINKER_FLAGS="-static-libstdc++ -static-libgcc -Wl,-rpath,'\$ORIGIN/lib'"
cmake --build $B/target --target mspacman_boot -j "${JOBS:-5}"
# Paket zusammenstellen: Programm, Oberflaeche, Konfiguration, SDL3. Keine Spieldaten.
P=/src/dist/mspacman-deck
mkdir -p $P/lib
x86_64-linux-gnu-strip -o $P/mspacman $B/target/game/mspacman
cp -r $B/target/game/frontend $P/
cp /src/game/mspacman.toml $P/
if [ -d /src/dist-music ]; then mkdir -p $P/music; cp /src/dist-music/track*.flac $P/music/; else echo "no replacement music"; fi
cp -L /usr/lib/x86_64-linux-gnu/libSDL3.so.0 $P/lib/
cat > $P/start.sh <<'S'
#!/bin/sh
# Startet das Spiel. Liegt ein .chd neben dieser Datei, startet es direkt im Vollbild, sonst oeffnet
# sich das Startfenster, in dem man das Disc-Image waehlt.
cd "$(dirname "$(readlink -f "$0")")" || exit 1
[ $# -gt 0 ] && exec ./mspacman "$@"
for d in *.chd; do
  [ -f "$d" ] || continue
  ./mspacman --window --set fullscreen=true --disc "$PWD/$d"
  code=$?
  [ $code -eq 2 ] || exit $code  # 2: Dieses Image passt nicht, dann das naechste versuchen.
done
exec ./mspacman --launcher --set fullscreen=true
S
chmod +x $P/start.sh $P/mspacman
echo "== benoetigte Bibliotheken"
for f in $P/mspacman $P/lib/libSDL3.so.0; do echo "$f"; x86_64-linux-gnu-objdump -p $f | awk '/NEEDED|RUNPATH/{print "  "$2}'; \
  x86_64-linux-gnu-objdump -T $f | grep -o 'GLIBC_[0-9.]*' | sort -Vu | tail -1; done
