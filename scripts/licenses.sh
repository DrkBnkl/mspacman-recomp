#!/usr/bin/env bash
# Copies the licence texts of the program and its built-in components into a package.   scripts/licenses.sh BUILD_FOLDER TARGET_FOLDER
set -euo pipefail
b=$1; mkdir -p "$2"; t=$(cd "$2" && pwd); b=$(cd "$b" && pwd); cd "$(dirname "$0")/.."; e=dreamcomp/engine/third_party
cp LICENSE "$t/GPL-2.0.txt"; cp THIRD_PARTY.md "$t/"; cp dreamcomp/THIRD_PARTY_NOTICES.md "$t/dreamcomp-notices.md"
cp $e/tinycc/COPYING "$t/TinyCC-LGPL-2.1.txt"; cp $e/tomlplusplus/LICENSE "$t/tomlplusplus.txt"; cp $e/libchdr/LICENSE.txt "$t/libchdr.txt"
cp container/zstd-LICENSE.txt "$t/zstd.txt"; sed -n 2,27p $e/libchdr/deps/miniz-*/miniz.c > "$t/miniz.txt"; cp $e/libchdr/deps/lzma-*/LICENSE "$t/LZMA-SDK.txt"
cp "$b/_deps/dreamcomp_rmlui-src/LICENSE.txt" "$t/RmlUi.txt"; cp "$b/_deps/dreamcomp_freetype-src/docs/FTL.TXT" "$t/FreeType.txt"
cp container/SDL3-LICENSE.txt "$t/SDL3.txt"
echo "The source code of the program, with the scripts that build it: https://github.com/DrkBnkl/mspacman-recomp" > "$t/SOURCE.txt"
