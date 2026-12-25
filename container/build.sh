#!/usr/bin/env bash
# Laeuft im Container (scripts/build-linux.sh ruft es auf). /src ist das Projekt.
set -euo pipefail
B=/src/build-linux
cmake -S /src -B $B/target -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=/src/container/amd64.cmake \
  -DDREAM_RENDERER=ON -DDREAM_WERROR=OFF -DDREAM_BUILD_TESTS=OFF -DDREAM_DEV_INTERPRETER=ON \
  -DCMAKE_CXX_FLAGS="-march=x86-64-v3" -DCMAKE_C_FLAGS="-march=x86-64-v3" \
  -DCMAKE_EXE_LINKER_FLAGS="-static-libstdc++ -static-libgcc -Wl,-rpath,'\$ORIGIN/../lib'"
cmake --build $B/target --target mspacman_boot -j "${JOBS:-5}"
# AppImage zusammenstellen: Programm, Oberflaeche, Konfiguration, SDL3. Keine Spieldaten.
A=/tmp/AppDir; N=MsPacMan-Linux-x86_64.AppImage
mkdir -p $A/usr/bin $A/usr/lib $A/usr/share/licenses /src/dist
x86_64-linux-gnu-strip -o $A/usr/bin/mspacman $B/target/game/mspacman
cp -r $B/target/game/frontend /src/game/mspacman.toml $A/usr/bin/
bash /src/scripts/licenses.sh $B/target $A/usr/share/licenses/mspacman
if [ -d /src/dist-music ]; then mkdir -p $A/usr/bin/music; cp /src/dist-music/track*.flac $A/usr/bin/music/; else echo "no replacement music"; fi
cp -L /usr/lib/x86_64-linux-gnu/libSDL3.so.0 $A/usr/lib/; x86_64-linux-gnu-strip $A/usr/lib/libSDL3.so.0
cp /src/container/AppRun /src/container/mspacman.desktop /src/recomplauncher.json $A/
cp /src/container/icon.png $A/mspacman.png; ln -s mspacman.png $A/.DirIcon
chmod -R u+w,go-w,a+rX $A; chmod 755 $A/AppRun $A/usr/bin/mspacman
if find $A -iname '*.chd' -o -iname '1ST_READ*' -o -iname '*.gdi' | grep -q .; then echo "Spieldaten im Paket!" >&2; exit 1; fi
mksquashfs $A /tmp/a.sqfs -root-owned -noappend -no-xattrs -comp gzip -quiet > /dev/null
# Erst daneben, dann an seinen Platz: ein laufendes Spiel behaelt so seine alte Datei.
cat /opt/runtime /tmp/a.sqfs > /src/dist/$N.neu; chmod 755 /src/dist/$N.neu; mv /src/dist/$N.neu /src/dist/$N
echo "== benoetigte Bibliotheken"
for f in $A/usr/bin/mspacman $A/usr/lib/libSDL3.so.0; do echo "$f"; x86_64-linux-gnu-objdump -p $f | awk '/NEEDED|RUNPATH|RPATH/{print "  "$2}'; \
  x86_64-linux-gnu-objdump -T $f | grep -o 'GLIBC_[0-9.]*' | sort -Vu | tail -1; done
