#!/usr/bin/env bash
# Einmal im Container, rund eine Stunde: ps4-kit holen, libc++ und den Grafiktreiber (Mesa, RADV) fuer die PS4 bauen. Alles landet im Volume /root.
set -euo pipefail
export HOME=/root LC_ALL=C.UTF-8 JOBS="${JOBS:-6}"; cd /root; git config --global --add safe.directory '*'
[ -d ps4-kit ] || git clone -q https://github.com/iHaiDeeZ/ps4-kit ps4-kit
git -C ps4-kit checkout -q 9c4db0d987978a6f8220df19c1b2b7f4ca25ffb1
bash ps4-kit/toolchain/build-libcxx.sh > libcxx.log 2>&1 || { tail -40 libcxx.log; exit 1; }
bash ps4-kit/scripts/seed-build-tree.sh
[ -d ps4kit-build/src/mesa/.git ] || { git clone -q --depth 1 --branch mesa-26.0.8 https://gitlab.freedesktop.org/mesa/mesa.git ps4kit-build/src/mesa.neu
  git -C ps4kit-build/src/mesa.neu checkout -q -b ps4-kit
  git -C ps4kit-build/src/mesa.neu -c user.name=ps4-kit -c user.email=ps4-kit@localhost am -q /root/ps4-kit/gpu/mesa-patches/*.patch; mv ps4kit-build/src/mesa.neu ps4kit-build/src/mesa; }
bash ps4-kit/gpu/build-mesa.sh > mesa.log 2>&1 || { tail -40 mesa.log; exit 1; }
T=ps4kit-build/tools; mkdir -p $T; [ -e $T/dotnet ] || ln -s "$(dirname "$(readlink -f "$(command -v dotnet)")")" $T/dotnet
bash ps4-kit/scripts/build-pkgtool.sh
S=ps4kit-build/sysroot; P=/opt/pacbrew/ps4/openorbis/usr; cp $P/lib/libz.a $S/lib/; cp $P/include/zlib.h $P/include/zconf.h $S/include/
