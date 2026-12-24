# Ms. Pac-Man Maze Madness: static recompilation for macOS, Steam Deck and Windows

A native port of the Dreamcast game *Ms. Pac-Man Maze Madness* (USA, T1404N), made with
[dreamcomp](https://github.com/cherryduck/dreamcomp): the game's SH-4 code is translated to C++ once and
compiled natively; dreamcomp's runtime stands in for the graphics chip, the sound chip and the disc drive.

**This repository contains no game data**: no code, graphics or audio of the game. You need your own copy of
the disc (USA, T1404N) as an image, both to build the program and to play. Built programs contain translated
game code and must not be distributed.

## What it adds

- Widescreen that shows more of the world instead of stretching it. The picture follows the shape of the
  window (16:10, 16:9, up to 32:9); the menu entry Aspect also offers 4:3.
- Optional helps and extras: half damage, recovering energy, endless energy or lives, all levels open,
  random levels, new mazes, playing as Pac-Man.
- Optional looks and screen effects, softer sound effects, your own music.
- One switch, "Play all original", that turns all of this off again.

The game has not been played through to the end with this port. What was tested and what is still open is
in [docs/FINDINGS.md](docs/FINDINGS.md).

## Building

Builds run on a Mac with Apple silicon.

1. Install the tools:

       brew install cmake ninja shaderc sdl3 molten-vk vulkan-headers vulkan-loader

   Python 3 and Git are needed too.

2. Fetch the engine. This clones dreamcomp into `dreamcomp/` at commit
   `7b1ed596a0d3b23c616ef621de9981a12bad1d18`, applies the 21 patches from `patches/` and builds a shared
   libchdr, which step 3 uses to read `.chd` images:

       scripts/setup-engine.sh

3. Unpack your own disc. This checks the image and writes the game's program file to `game/extracted/`,
   where the translator reads it:

       scripts/extract-disc.sh IMAGE.chd

4. Build:

       scripts/build-mac.sh      # Mac app, written to dist/
       scripts/build-deck.sh     # Steam Deck version, written to dist/mspacman-deck/
       scripts/build-windows.sh  # Windows version, written to dist/mspacman-windows/

   `build-deck.sh` and `build-windows.sh` cross-compile in Debian containers and need Apple's `container` tool.
   The Windows version needs Windows 10 (1903 or later), a processor with AVX2 and a Vulkan driver.

The packages contain no disc image. The program asks for one in its start window. On the Steam Deck,
`start.sh` starts the game directly if a matching `.chd` lies next to it.

`extracted/`, `gen/`, `build*/`, `dist/` and disc images are in `.gitignore`. Keep them out of Git.

### Copying to a Steam Deck

    scripts/deploy-deck.sh [deck@steamdeck]

This copies `dist/mspacman-deck/` and the `.chd` images in the project folder to `~/Games/mspacman-deck` over
SSH. Images with `(EU)` in the name are skipped, because the EU release does not have the matching program
file. Once beforehand, in desktop mode on the Deck, set a password with `passwd` and run
`sudo systemctl enable --now sshd`. Then add `start.sh` to Steam as a non-Steam game.

### Tests

    scripts/test.sh [IMAGE.chd]

Runs all checks on the Mac, in about 70 seconds after the first build. Without an argument it looks for
`Ms Pac-Man Maze Madness (US).chd` in the project folder. If the image or the unpacked levels (see
[Random levels](docs/FINDINGS.md#random-levels-in-the-3d-worlds)) are missing, the checks that need them are skipped.

## Controls

Keyboard: arrow keys, Z X A S = A B X Y, Enter = Start, Esc = menu, F3 = original view, F10 = frame rate.
Controllers work too.

## Your own music

No music is included. You can replace the CD music with your own FLAC files (16 bit, 44.1 kHz, stereo):

- Name them `trackNN.flac`, where NN is the number of the CD track. The songs are tracks 4 to 18; see the
  [track table](docs/PLAN.md#cd-music-measured).
- The optional tag `LOOPSTART` sets the point, in samples, to which the music jumps back when it repeats.
- Put them in a folder `music/` next to the program or in the settings folder
  (macOS: `~/Library/Application Support/dreamcomp/mspacman/`, Linux: `~/.config/dreamcomp/mspacman/`,
  Windows: `%APPDATA%\dreamcomp\mspacman\`).
  If both exist, the one next to the program is used.
- If `dist-music/trackNN.flac` files exist in the project folder, the packaging scripts add them to the package.

In the menu under Sound, the replacement music is the choice called "Soft".

## Documentation

- [docs/FINDINGS.md](docs/FINDINGS.md): status, test results, memory addresses, data formats
- [docs/PLAN.md](docs/PLAN.md): the original plan, condensed
- [THIRD_PARTY.md](THIRD_PARTY.md): dreamcomp, libraries and fonts, with their licenses

Comments in the source code are mostly in German.

## License and trademarks

The source code in this repository is licensed under the GNU General Public License, version 2; see
[LICENSE](LICENSE). The port links dreamcomp, which is GPL-2.0.

This project is not affiliated with or endorsed by the rights holders of the game. All names and trademarks
belong to their owners.
