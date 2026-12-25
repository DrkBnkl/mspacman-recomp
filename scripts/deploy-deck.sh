#!/usr/bin/env bash
# Kopiert die AppImage samt Disc-Image per SSH auf das Steam Deck.
#   scripts/deploy-deck.sh [deck@steamdeck]
# Vorher auf dem Deck im Desktop-Modus einmalig: "passwd" und "sudo systemctl enable --now sshd".
set -euo pipefail
cd "$(dirname "$0")/.."
host="${1:-deck@steamdeck}"
[ -x dist/MsPacMan-Linux-x86_64.AppImage ] || { echo "erst scripts/build-linux.sh ausfuehren" >&2; exit 1; }
# Nur Images, mit denen das Spiel laeuft: Die EU-Fassung hat keine passende Startdatei.
discs=()
for d in ./*.chd; do
  case "$d" in *"(EU)"*) ;; *) [ -f "$d" ] && discs+=("$d") ;; esac
done
[ ${#discs[@]} -gt 0 ] || { echo "kein passendes Disc-Image (.chd) im Projektordner" >&2; exit 1; }
# Das Image kommt gleich an seinen Platz: So erkennt rsync es beim naechsten Mal wieder und laesst es aus.
rsync -rlt --progress --rsync-path='mkdir -p Games/mspacman && rsync' \
  dist/MsPacMan-Linux-x86_64.AppImage "${discs[@]}" "$host:Games/mspacman/"
ssh "$host" 'ls -la ~/Games/mspacman'
echo "Auf dem Deck in Steam: Spiel hinzufuegen > Steam-fremdes Spiel > ~/Games/mspacman/MsPacMan-Linux-x86_64.AppImage"
