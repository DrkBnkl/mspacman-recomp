#!/usr/bin/env bash
# Kopiert die Deck-Version samt Disc-Image per SSH auf das Steam Deck.
#   scripts/deploy-deck.sh [deck@steamdeck]
# Vorher auf dem Deck im Desktop-Modus einmalig: "passwd" und "sudo systemctl enable --now sshd".
set -euo pipefail
cd "$(dirname "$0")/.."
host="${1:-deck@steamdeck}"
[ -x dist/mspacman-deck/start.sh ] || { echo "erst scripts/build-deck.sh ausfuehren" >&2; exit 1; }
# Nur Images, mit denen das Spiel laeuft: Die EU-Fassung hat keine passende Startdatei.
discs=()
for d in ./*.chd; do
  case "$d" in *"(EU)"*) ;; *) [ -f "$d" ] && discs+=("$d") ;; esac
done
[ ${#discs[@]} -gt 0 ] || { echo "kein passendes Disc-Image (.chd) im Projektordner" >&2; exit 1; }
# Das Image kommt gleich an seinen Platz: So erkennt rsync es beim naechsten Mal wieder und laesst es aus.
rsync -rlt --progress --rsync-path='mkdir -p Games/mspacman-deck && rsync' \
  dist/mspacman-deck/ "${discs[@]}" "$host:Games/mspacman-deck/"
ssh "$host" 'cd ~/Games/mspacman-deck && chmod +x start.sh mspacman && ls -la'
echo "Auf dem Deck in Steam: Spiel hinzufuegen > Steam-fremdes Spiel > ~/Games/mspacman-deck/start.sh"
