#!/usr/bin/env bash
# Baut "dist/Ms. Pac-Man Maze Madness.app": eigenstaendig, ohne Spieldaten (das Disc-Image waehlt man
# im Startfenster). Braucht cmake, ninja, shaderc, sdl3, molten-vk und vulkan-loader aus Homebrew.
set -euo pipefail
cd "$(dirname "$0")/.."
# Wie die SDL-Bibliothek, die ins Paket kommt: sonst verlangt das Programm ein neueres macOS als die Info.plist sagt.
target=$(otool -l "$(brew --prefix)/opt/sdl3/lib/libSDL3.0.dylib" | awk '/minos/{print $2; exit}')
cmake -S . -B build -DCMAKE_OSX_DEPLOYMENT_TARGET="$target" -G Ninja -DCMAKE_BUILD_TYPE=Release -DDREAM_RENDERER=ON \
  -DDREAM_WERROR=OFF -DDREAM_BUILD_TESTS=OFF -DDREAM_DEV_INTERPRETER=ON
cmake --build build --target mspacman_boot
app="dist/Ms. Pac-Man Maze Madness.app"; c="$app/Contents"; brew=$(brew --prefix)
mkdir -p "$c/MacOS" "$c/Frameworks" "$c/Resources/vulkan/icd.d" "$c/Resources/game"
# Erst entfernen: ein noch laufendes Spiel behaelt so seine alte Datei, statt abzustuerzen.
rm -f "$c/MacOS/mspacman" "$c"/Frameworks/*.dylib
cp -f build/game/mspacman "$c/MacOS/mspacman"
cp -Rf build/game/frontend "$c/Resources/"
cp -f game/mspacman.toml "$c/Resources/mspacman.toml"
for l in sdl3/lib/libSDL3.0.dylib vulkan-loader/lib/libvulkan.1.dylib molten-vk/lib/libMoltenVK.dylib; do
  cp -fL "$brew/opt/$l" "$c/Frameworks/"; chmod u+w "$c/Frameworks/$(basename $l)"
  install_name_tool -id "@rpath/$(basename $l)" "$c/Frameworks/$(basename $l)" 2>/dev/null
done
# Das Programm sucht Oberflaeche und Konfiguration neben sich: Verweise nach Resources.
if [ -d dist-music ]; then mkdir -p "$c/Resources/music"; cp -f dist-music/track*.flac "$c/Resources/music/"; ln -sfn ../Resources/music "$c/MacOS/music"
else echo "no replacement music (dist-music/trackNN.flac)" >&2; fi
ln -sfn ../Resources/frontend "$c/MacOS/frontend"; ln -sfn ../Resources/mspacman.toml "$c/MacOS/mspacman.toml"
cat > "$c/Resources/vulkan/icd.d/MoltenVK_icd.json" <<J
{"file_format_version": "1.0.0", "ICD": {"library_path": "../../../Frameworks/libMoltenVK.dylib", "api_version": "1.4.0", "is_portability_driver": true}}
J
for l in sdl3/lib/libSDL3.0.dylib vulkan-loader/lib/libvulkan.1.dylib; do
  install_name_tool -change "$brew/opt/$l" "@executable_path/../Frameworks/$(basename $l)" "$c/MacOS/mspacman" 2>/dev/null
done
min=$(otool -l "$c/Frameworks/libSDL3.0.dylib" | awk '/minos/{print $2; exit}')
cat > "$c/Info.plist" <<P
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>mspacman</string>
<key>CFBundleIdentifier</key><string>local.mspacman-recomp</string>
<key>CFBundleName</key><string>Ms. Pac-Man Maze Madness</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>0.2.2</string>
<key>CFBundleVersion</key><string>1</string>
<key>LSMinimumSystemVersion</key><string>${min}</string>
<key>LSApplicationCategoryType</key><string>public.app-category.games</string>
<key>NSHighResolutionCapable</key><true/>
</dict></plist>
P
rmdir "$c/Resources/game" 2>/dev/null || true
scripts/licenses.sh build "$c/Resources/licenses"
cp -fL "$brew/opt/molten-vk/LICENSE" "$c/Resources/licenses/MoltenVK.txt"; cp -fL "$brew/opt/vulkan-loader/LICENSE.txt" "$c/Resources/licenses/Vulkan-loader.txt"
for f in "$c"/Frameworks/*.dylib; do codesign -f -s - "$f" 2>/dev/null; done
codesign -f -s - "$app" 2>/dev/null; codesign --verify --deep --strict "$app"
touch "$app"  # Der Finder zeigt das Datum des Ordners, nicht das des Programms darin.
if find "$app" -iname '*.chd' -o -iname '1ST_READ*' | grep -q .; then echo "Spieldaten im Paket!" >&2; exit 1; fi
cp -f recomplauncher.json dist/   # liegt im Zip neben der App
echo "fertig: $app"
