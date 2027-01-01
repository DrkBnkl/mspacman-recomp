#!/usr/bin/env bash
# Packt das fertige Programm zu einer PKG nach dist/ps4. Laeuft nach ps4/build.sh im Container. Das Paket enthaelt uebersetzten Code des
# Spiels und, wenn vorhanden, das Abbild aus disc/: nur fuer den eigenen Gebrauch, nicht weitergeben.
set -euo pipefail
export HOME=/root; source "$HOME/ps4-kit/toolchain/env.sh"; export OPENORBIS="${OPENORBIS:-/opt/pacbrew/ps4/openorbis}"
B=/root/recomp/mspacman; S=$B/stage; O=/src/dist/ps4; rm -rf "$S"; mkdir -p "$S/sce_sys" "$O"
version=$(sed -n 's/^project(mspacman_recomp VERSION \([0-9.]*\).*/\1/p' /src/CMakeLists.txt); [ -n "$version" ] || { echo "Keine Version in CMakeLists.txt" >&2; exit 1; }
cp "$B/b/mspacman_boot_eboot/eboot.bin" "$S/"; cp /src/game/mspacman.toml "$S/"; cp /src/container/icon.png "$S/sce_sys/icon0.png"
cp -R "$B/b/game/frontend" "$S/"
disc=$(find /src/disc -name '*.chd' 2>/dev/null | head -1); [ -z "$disc" ] || cp "$disc" "$S/disc.chd"
IFS=. read -r a b c <<< "$version"; v=$(printf '%02d.%d%d' "$a" "$b" "${c:-0}")
rm -f "$O"/*.pkg
pkg=$(NO_RIGHT_SPRX=1 bash "$HOME/ps4-kit/scripts/make-pkg.sh" "$S" MSPC00001 "Ms. Pac-Man Maze Madness" "$v" MSPACMANRECOMP "$B" | tail -1)
"${PKGTOOL:-/root/ps4kit-build/tools/pkgtool-fixed/PkgTool.Core}" pkg_validate "$pkg" | tee "$B/validate.log"
! grep -v '^\[OK\]' "$B/validate.log" | grep '^\[' || { echo "Das Paket ist fehlerhaft" >&2; exit 1; }
cp "$pkg" "$O/"; cd "$O"; sha256sum ./*.pkg | sed 's#\./##' | tee SHA256SUMS
