#!/usr/bin/env bash
# SDL 3 fuer die PS4, statisch, mit den drei Treibern dieses Ordners. Laeuft im Container (siehe ../Containerfile).
#   build.sh QUELLARCHIV BAUORDNER ZIELORDNER
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd); source "$HOME/ps4-kit/toolchain/env.sh"
archive=$1 build=$2 out=$3; sum=$(cat "$here"/*.c "$here/build.sh" "$archive" | sha256sum | cut -d' ' -f1)
[ "$(cat "$out/stamp" 2>/dev/null)" != "$sum" ] || { echo "SDL 3: schon gebaut"; exit 0; }
echo "9c75cf16330322c217dedd2e0609f1124f1b54b8633e763467b4684d0f4334a3  $archive" | sha256sum -c --quiet
rm -rf "$build"; mkdir -p "$build/x"
# Nicht mit tar: unter Rosetta fehlt ein Systemaufruf, den es braucht.
python3 -I -c 'import sys, tarfile; tarfile.open(sys.argv[1]).extractall(sys.argv[2], filter="data")' "$archive" "$build/x"; mv "$build"/x/* "$build/src"
cp "$here/video.c" "$build/src/src/video/dummy/SDL_nullvideo.c"
cp "$here/audio.c" "$build/src/src/audio/dummy/SDL_dummyaudio.c"
cp "$here/joystick.c" "$build/src/src/joystick/dummy/SDL_sysjoystick.c"
# SDL kennt die PS4 nicht; ihr Kern ist ein FreeBSD.
printf 'include(%s/toolchain/ps4-kit-toolchain.cmake)\nset(CMAKE_SYSTEM_NAME FreeBSD)\n' "$PS4_KIT" > "$build/toolchain.cmake"
env -u CFLAGS -u CXXFLAGS -u LDFLAGS cmake -S "$build/src" -B "$build/b" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$build/toolchain.cmake" \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY -DCMAKE_INSTALL_PREFIX="$out" -DCMAKE_INSTALL_LIBDIR=lib \
  -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF -DSDL_UNIX_CONSOLE_BUILD=ON \
  -DSDL_DEPS_SHARED=OFF -DSDL_OPENGL=OFF -DSDL_OPENGLES=OFF -DSDL_X11=OFF -DSDL_WAYLAND=OFF -DSDL_KMSDRM=OFF -DSDL_OFFSCREEN=OFF \
  -DSDL_ALSA=OFF -DSDL_OSS=OFF -DSDL_JACK=OFF -DSDL_PIPEWIRE=OFF -DSDL_PULSEAUDIO=OFF -DSDL_SNDIO=OFF -DSDL_DISKAUDIO=OFF \
  -DSDL_HIDAPI=OFF -DSDL_VIRTUAL_JOYSTICK=OFF -DSDL_HAPTIC=OFF -DSDL_CAMERA=OFF -DSDL_SENSOR=OFF -DSDL_LIBUDEV=OFF -DSDL_DBUS=OFF \
  -DSDL_IBUS=OFF -DSDL_DIALOG=OFF -DSDL_TRAY=OFF -DSDL_VULKAN=ON -DSDL_RENDER_VULKAN=ON -DSDL_CLOCK_GETTIME=ON > "$build/configure.log" 2>&1 ||
  { tail -40 "$build/configure.log"; exit 1; }
cmake --build "$build/b" -j"$JOBS" > "$build/build.log" 2>&1 || { grep -E 'error' -A4 "$build/build.log" | head -60; exit 1; }
rm -rf "$out"; cmake --install "$build/b" > /dev/null
sed -i 's/"-pthread"/""/' "$out/lib/cmake/SDL3/SDL3staticTargets.cmake"   # den Schalter kennt ld.lld nicht, und noetig ist er hier nicht
echo "$sum" > "$out/stamp"; ls -la "$out/lib"
