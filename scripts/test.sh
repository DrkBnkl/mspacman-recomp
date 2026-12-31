#!/usr/bin/env bash
# Alle Pruefungen am Mac, ein Befehl:  scripts/test.sh [IMAGE.chd]
# Baut, was fehlt, und endet mit 0, wenn nichts fehlschlug. Einstellungen und Speicherkarte des Spielers
# bleiben unberuehrt. Ergebnisse liegen in work/test/ (nicht in Git).
#   BILDER=6000  Laenge der Spiellaeufe; ab etwa 3400 laeuft das erste Level
set -uo pipefail
# Schlaeft der Mac ein, stehen die Laeufe still.
[ -n "${WACH:-}" ] || ! command -v caffeinate > /dev/null || WACH=1 exec caffeinate -i "$0" "$@"
cd "$(dirname "$0")/.."
disc=${1:-Ms Pac-Man Maze Madness (US).chd}; frames=${BILDER:-6000}; out=work/test
rm -rf "$out"; mkdir -p "$out"
bad=0; skipped=0
ok()   { echo "  ok      $1"; }
fail() { echo "  FEHLER  $1"; bad=$((bad + 1)); }
skip() { echo "  fehlt   $1"; skipped=$((skipped + 1)); }
check() { local what=$1; shift; if "$@"; then ok "$what"; else fail "$what"; fi; }

echo "Bauen"
flags=(-G Ninja -DCMAKE_BUILD_TYPE=Release -DDREAM_RENDERER=ON -DDREAM_WERROR=OFF)
port=("${flags[@]}" -DDREAM_BUILD_TESTS=OFF -DDREAM_DEV_INTERPRETER=ON)
# Vergleichsstand: dasselbe Programm ohne unsere Eingriffe, also mit leerem [hooks]. Das Programm uebersetzt das Spiel
# beim Start nach dieser Datei, ein zweiter Bau ist nicht noetig.
sed -E '/^0x[0-9A-Fa-f]+ = "/d' game/mspacman.toml > "$out/nohooks.toml"
if cmp -s game/mspacman.toml "$out/nohooks.toml"; then echo "Keine Hooks in game/mspacman.toml gefunden" >&2; exit 1; fi
build() { # Name, Quelle, Bauordner, Ziel, Schalter
  local name=$1 src=$2 dir=$3 target=$4; shift 4
  { [ -f "$dir/build.ninja" ] || cmake -S "$src" -B "$dir" "$@"; } > "$out/build-$name.log" 2>&1 &&
    cmake --build "$dir" --target "$target" >> "$out/build-$name.log" 2>&1 && return
  tail -20 "$out/build-$name.log" >&2; echo "Bau $name fehlgeschlagen" >&2; exit 1
}
build spiel . build mspacman_boot "${port[@]}"
build engine dreamcomp/engine build-tests all "${flags[@]}" -DDREAM_BUILD_TESTS=ON
for t in neighbours random_levels new_maze glow signs; do
  c++ -std=c++20 -O2 -Isrc -Idreamcomp/engine/runtime/include -Idreamcomp/engine/render/include tests/${t}_test.cpp dreamcomp/engine/runtime/src/mem/dc_memory.cpp -o "$out/$t" 2> "$out/$t.build" ||
    { cat "$out/$t.build" >&2; exit 1; }
done

echo "Einzelpruefungen"
levels=work/levels
"$out/neighbours" > "$out/neighbours.log" 2>&1 & p1=$!
(cd build-tests && ctest -j2 --timeout 120) > "$out/engine.log" 2>&1 & p2=$!
if [ -f $levels/levels.txt ]; then
  "$out/random_levels" $levels > "$out/random_levels.log" 2>&1 & p3=$!
  "$out/new_maze" $levels > "$out/new_maze.log" 2>&1 & p4=$!
fi
check "Nachbarbereiche" wait $p1
check "Leuchten der grossen Pillen" "$out/glow"
check "Tafeln ueber den Toren" "$out/signs"
wait $p2; code=$?
check "Engine ($(grep -c 'Skipped *[0-9.]* sec' "$out/engine.log") uebersprungen)" test $code -eq 0
if [ -f $levels/levels.txt ]; then
  check "Zufallslevel" wait $p3
  check "Neue Labyrinthe" wait $p4
else skip "ausgepackte Level in $levels (scripts/extract-levels.py): Zufallslevel, neue Labyrinthe"; fi
check "keine Spieldaten in Git" python3 dreamcomp/tools/audit.py assets

echo "Spiellaeufe, $frames Bilder: Titel, Kugelwelt, erstes Level"
if [ ! -f "$disc" ]; then
  skip "Disc-Image \"$disc\": alle Spiellaeufe"
else
  keys="start@1000,start@1150,start@1500,a@1700,a@1900,a@2100,a@2300,a@2500,a@2700,a@2900"
  for ((f = 3440; f < frames; f += 24)); do keys+=",right@$f,b@$((f + 4)),a@$((f + 8)),down@$((f + 16))"; done
  : > "$out/standard.ini"; : > "$out/standard2.ini"; : > "$out/ohne.ini"
  printf '%s\n' play_original=true random_levels=3 new_mazes=2 play_pacman=true jump=true assist_damage=true cheat_lives=true all_levels=true > "$out/original.ini"
  printf '%s\n' aspect=original effects=original > "$out/vierdrei.ini"
  run() { # Name, Programm, Konfiguration, weitere Schalter
    "$2" --config "$3" --disc "$disc" --settings "$out/$1.ini" --vmu "$out/$1.vmu" --unthrottled --no-audio \
      --rtc-seed 1000000 --max-frames "$frames" --press "$keys" --write-hash "$out/$1.hash" --report "$out/$1.rep" "${@:4}" > "$out/$1.log" 2>&1
  }
  pids=()
  run ohne build/game/mspacman "$out/nohooks.toml" & pids+=($!)
  for n in standard original vierdrei; do run $n build/game/mspacman game/mspacman.toml & pids+=($!); done
  run standard2 build/game/mspacman game/mspacman.toml --save-state 1400 "$out/kugel.state" --save-state 2400 "$out/laden.state" \
    --save-state 3400 "$out/level.state" & pids+=($!)
  i=0
  for n in ohne standard original vierdrei standard2; do
    if ! wait ${pids[$i]}; then fail "Lauf $n bricht ab, siehe $out/$n.log"
    elif [ "$(wc -l < "$out/$n.hash")" -lt "$frames" ]; then fail "Lauf $n ist zu kurz"
    else
      grep -qE 'untranslated call targets: 0$' "$out/$n.log" && grep -qE 'unmapped memory accesses: 0$' "$out/$n.log" ||
        fail "Lauf $n: nicht uebersetzte Ziele oder Zugriffe ins Leere, siehe $out/$n.log"
    fi
    i=$((i + 1))
  done
  same() { [ -s "$out/$1.hash" ] && cmp -s "$out/$1.hash" "$out/$2.hash" && return
    echo "          erstes anderes Bild: $(diff "$out/$1.hash" "$out/$2.hash" 2>/dev/null | sed -n 's/^< //p' | head -1 | cut -d' ' -f1)"; return 1; }
  differ() { ! cmp -s "$out/$1.hash" "$out/$2.hash"; }
  check "zwei gleiche Laeufe sind gleich, auch wenn einer den Zustand sichert" same standard standard2
  # Von dort weiter: ab dem zweiten Bild jede Zeile wie im durchgehenden Lauf (die erste traegt die Uhrzeit der Fortsetzung).
  resumed() {
    sed '1,2d' "$out/$1.hash" > "$out/$1.rest"
    [ "$(wc -l < "$out/$1.rest")" -gt 50 ] && cmp -s "$out/$1.rest" <(tail -n "$(wc -l < "$out/$1.rest")" "$out/standard.hash")
  }
  for n in kugel laden level; do : > "$out/weiter-$n.ini"; run weiter-$n build/game/mspacman game/mspacman.toml --resume "$out/$n.state" & done; wait
  for n in kugel laden level; do check "Weiterspielen ($n) wie der durchgehende Lauf" resumed weiter-$n; done
  check "\"Play all original\" wie ohne Eingriffe, auch mit Hilfen" same ohne original
  check "4:3 mit Originaleffekten wie ohne Eingriffe" same ohne vierdrei
  check "Breitbild weicht ab (sonst taugt der Vergleich nicht)" differ ohne standard
fi
echo "$bad Fehler, $skipped ausgelassen, $SECONDS s"
[ $bad -eq 0 ]
