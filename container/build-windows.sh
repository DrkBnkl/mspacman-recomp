#!/usr/bin/env bash
# Laeuft im Container (scripts/build-windows.sh ruft es auf). /src ist das Projekt.
set -euo pipefail
B=/src/build-windows; G=x86_64-w64-mingw32; P=/src/dist/mspacman-windows; mkdir -p $B
# Einbindung von vulkan-1.dll: alle Kernfunktionen aus den Kopfdateien
mkdir -p /opt/vulkan/include; cp -r /usr/include/vulkan /usr/include/vk_video /opt/vulkan/include/
{ echo "LIBRARY vulkan-1.dll"; echo EXPORTS; cat /usr/include/vulkan/vulkan_core.h | grep -oE 'VKAPI_CALL vk[A-Za-z0-9]+' | awk '{print $2}' | sort -u
  echo vkCreateWin32SurfaceKHR; echo vkGetPhysicalDeviceWin32PresentationSupportKHR; } > /opt/vulkan/v.def
$G-dlltool -d /opt/vulkan/v.def -l /opt/vulkan/libvulkan-1.a
cmake -S /src/dreamcomp/engine -B $B/host -G Ninja -DCMAKE_BUILD_TYPE=Release -DDREAM_RENDERER=OFF \
  -DDREAM_BUILD_TESTS=OFF -DDREAM_WERROR=OFF > $B/host.log 2>&1 || { tail -30 $B/host.log; exit 1; }
T=$(ninja -C $B/host -t targets all | sed -n 's/^\(.*dream-translate\): .*EXECUTABLE.*/\1/p' | head -1)
cmake --build $B/host --target "$T" >> $B/host.log 2>&1 || { tail -30 $B/host.log; exit 1; }
F="-march=x86-64-v3 -DNOMINMAX -D_CRT_SECURE_NO_WARNINGS"
cmake -S /src -B $B/target -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=/src/container/windows.cmake -DDREAM_TRANSLATE_EXECUTABLE=$B/host/$T \
  -DDREAM_RENDERER=ON -DDREAM_WERROR=OFF -DDREAM_BUILD_TESTS=OFF -DDREAM_DEV_INTERPRETER=ON \
  -DDREAM_GEN_SHARDS=8 -DCMAKE_CXX_FLAGS="$F" -DCMAKE_C_FLAGS="$F" -DCMAKE_EXE_LINKER_FLAGS="-static" > $B/target.log 2>&1 || { tail -30 $B/target.log; exit 1; }
cmake --build $B/target --target mspacman_boot -j "${JOBS:-4}" >> $B/target.log 2>&1 || { grep -E "error|undefined|FAILED" $B/target.log | head -40; exit 1; }
# Paket zusammenstellen: Programm, Oberflaeche, Konfiguration, SDL3. Keine Spieldaten.
mkdir -p $P
$G-strip -o $P/mspacman.exe $B/target/game/mspacman.exe
cp -r $B/target/game/frontend $P/; cp /src/game/mspacman.toml /src/LICENSE /src/THIRD_PARTY.md $P/
if [ -d /src/dist-music ]; then mkdir -p $P/music; cp /src/dist-music/track*.flac $P/music/; else echo "no replacement music"; fi
cp /opt/sdl/SDL3-*/$G/bin/SDL3.dll $P/
printf 'Ms. Pac-Man Maze Madness for Windows (10 version 1903 or later, 64-bit,\r\nprocessor with AVX2, graphics driver with Vulkan)\r\n\r\nStart mspacman.exe and choose your own disc image (USA, T1404N, .chd).\r\nWindows may warn about an unknown publisher: "More info" > "Run anyway".\r\nEsc opens the menu.\r\n' > $P/README.txt
$G-objdump -p $P/mspacman.exe | grep "DLL Name"
