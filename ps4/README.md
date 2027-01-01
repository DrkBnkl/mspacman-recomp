# Ms. Pac-Man Maze Madness auf der PS4

Für eine PS4, die selbst gebaute Programme startet (GoldHEN). Auf der Konsole führt das Spiel keinen zur Laufzeit erzeugten Code aus. Deshalb wird es hier beim Bauen übersetzt, statt wie am PC bei jedem Start.

**Das Ergebnis enthält Code und Daten deines Spiels. Es ist nur für dich und darf nicht weitergegeben werden.** `dist/` und `work/` sind deshalb nicht im Git.

## Was wofür da ist

| Datei | Zweck |
|---|---|
| `container/Containerfile` | Abbild mit clang 21 und [OpenOrbis](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain) |
| `einrichten.sh` | holt [ps4-kit](https://github.com/iHaiDeeZ/ps4-kit), baut libc++ und den Grafiktreiber (Vulkan über Mesa) |
| `sdl3/` | Bild, Ton und Controller für SDL 3 auf der PS4 |
| `src/main.cpp` | Start, Protokoll, Ordner |
| `build.sh`, `paket.sh` | Programm und PKG bauen |

## Bauen

Mit Apples `container`; mit Docker geht es genauso. `/root` ist ein Volume, damit nur der erste Lauf lange dauert.

```bash
container build --arch amd64 -t ps4-recomp ps4/container
```

```bash
container volume create ps4-home
```

```bash
container run --rm --arch amd64 -c 6 -m 8g -v ps4-home:/root -v "$PWD":/src ps4-recomp bash /src/ps4/einrichten.sh
```

Dein Abbild liegt als `.chd` in `disc/`. Es wandert ins Paket; ein anderes unter `/data/mspacman/disc.chd` geht vor. Vorher einmal `scripts/setup-engine.sh` und `scripts/extract-disc.sh IMAGE.chd` ausführen.

```bash
container run --rm --arch amd64 -c 6 -m 8g -v ps4-home:/root -v "$PWD":/src ps4-recomp bash -c '/src/ps4/build.sh && /src/ps4/paket.sh'
```

Das Paket liegt danach in `dist/ps4/`, daneben die Prüfsumme. Der Quelltext von SDL 3.4.18 (`SDL3-3.4.18.tar.gz`) gehört nach `work/ps4/dl/`.

## Auf der Konsole

Einstellungen, Spielstände und Protokoll liegen in `/data/mspacman`: `log.txt` vom letzten Start, `log-vorher.txt` vom Start davor.
