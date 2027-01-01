# Ms. Pac-Man Maze Madness: native port for macOS, Steam Deck and Windows

<a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

An unofficial port of the Dreamcast game *Ms. Pac-Man Maze Madness* that runs as a normal program, with
widescreen, higher resolution, random mazes and more.

> **You need your own copy of the game to play.** The downloads contain no game code, graphics, sound or music.
> Without a disc image of the **USA Dreamcast version (T1404N)** the program does not start the game.
> See [What you need](#what-you-need).

> **New in 0.4.0: Ms. Pac-Man can jump!** Press B and she leaps over ghosts, animals, rolling rocks and lava tiles, a move
> the original never had. It is **experimental and off by default**: switch it on in the menu (Esc) under Game, "Jump (B)".
> See [Jumping](#jumping-experimental).

- [What is new compared with the Dreamcast](#what-is-new-compared-with-the-dreamcast)
- [What you need](#what-you-need)
- [Installing and starting](#installing-and-starting)
- [Known limits](#known-limits)
- [Controls](#controls)
- [Your own music](#your-own-music)
- [How it works](#how-it-works)
- [Building it yourself](#building-it-yourself)

## What is new compared with the Dreamcast

Everything here can be changed in the menu (Esc). **Play all original** switches all of it off at once, and
F3 shows the original view while you play.

### Picture

- **Real widescreen:** you see more of the world at the sides, nothing is stretched. The picture follows the
  shape of the window, from 4:3 to 32:9. On by default; "Original" gives 4:3. Neighboring areas stay in the picture
  with their characters.
- **Higher resolution:** a multiple of the console's 640×480. The default is 2x.
- **In-between frames** for displays with 120 Hz or more. The game itself always runs at 60.
- **Fewer picture faults:** the numbers above the gates and the glow of the power pellets are no longer cut off by walls.
- **Miniature and Toy look:** shows the world like a small model on a table, in four strengths.
- **Screen effects:** scanlines, VGA monitor, Trinitron, television, arcade, video cable, handheld, black and
  white; also curved glass and a TV or arcade cabinet frame.

### Jumping (experimental)

Ms. Pac-Man jumps when you press **B** (X on the keyboard). Off by default; switch it on in the menu under Game, "Jump (B)".

- **Passes over** ghosts, animals and other creatures, rolling and falling rocks, lava tiles, sparks and fire jets. Dots are eaten in
  the air as usual, ghosts are not.
- **Still dangerous:** landing in lava, explosions, lightning from above, poison crates and the last boss.
- Holes and blocks stay in the way: she can only jump along paths.
- For one player, and not in the boat level.

Tested by a program that jumped its way through 77 sections of all levels, but played by hand only in small parts. If something
odd happens, switch it off; it changes nothing in your saves.

### New ways to play

- **Random levels:** 12 variants with moved dots and closed paths. Every dot can still be reached.
- **New mazes** (experimental): 12 variants that replace the main maze with a completely new one, in worlds
  built from plain blocks. Only a small part of the game's mazes is affected; the others stay as they are.
- **Play as Pac-Man** instead of Ms. Pac-Man. Films, voices and menu pictures still show her.

### Help and cheats

- Half damage, or energy that slowly recovers
- Endless energy, endless lives, all levels open

These are off by default, as are the jump, random levels, new mazes and Pac-Man.

### Sound

- **Softer sound effects**, which also no longer pile up on top of each other. On by default.
- **Your own music:** replace the disc's songs with your own files, see [Your own music](#your-own-music).

## What you need

### 1. The game

| | |
|---|---|
| Version | *Ms. Pac-Man Maze Madness*, **Dreamcast, USA**, product number **T1404N**, V1.000 |
| Form | A disc image of your own copy as **`.chd`**, **`.gdi`** or **`.cue`** with all files that belong to it. Tested with `.chd`. |
| Does not work | Releases from other regions, and the versions for PlayStation or Nintendo 64 |

The program checks the image when you choose it and tells you if it is the wrong version. What counts is the
program file `1ST_READ.BIN` on the disc, with the SHA-1 `b7aa7007cb4646f0fdb9d779f1acf8a082e93ce9`.

This project does not provide disc images and does not say where to get them. Please do not ask for them.

### 2. A computer that fits

| System | Requirements | Tested |
|---|---|---|
| **macOS** | Mac with Apple silicon (M1 or later), macOS 27.0 or later. No Intel Macs. | On an M1 |
| **Steam Deck** | Nothing else | 0.3.1 and an earlier state of 0.4.0 played on a Deck; speed measured there with a recorded game (0.2.4) and in a level (0.3.1) |
| **Linux** | 64-bit x86-64-v3 processor (with AVX2), Vulkan driver, glibc 2.36 or later (from about 2022) | Only in a container |
| **Windows** | 64-bit Windows 10 version 1903 or later, processor with AVX2, graphics driver with Vulkan | Only under Wine, never on a real PC |

### What you do not need

- No Dreamcast, no BIOS files and no emulator.
- No tools and no building: that is only for people who want to change the program.
- No music files: the game plays its original music from your disc image.

## Installing and starting

Download the package for your system from the
[releases page](https://github.com/DrkBnkl/mspacman-recomp/releases). Unpack the zip files; the
AppImage is the program itself.

| System | File | Start |
|---|---|---|
| macOS | `MsPacMan-macOS-AppleSilicon.zip` | `Ms. Pac-Man Maze Madness.app` |
| Steam Deck, Linux | `MsPacMan-Linux-x86_64.AppImage` | the file itself, once it is marked as executable |
| Windows | `MsPacMan-Windows.zip` | `mspacman.exe` |

1. Start the program. It is not signed by a registered developer, so the system may block it the first time:
   - macOS: System Settings > Privacy & Security > "Open Anyway"
   - Windows: "More info" > "Run anyway"
   - Linux: right-click > Properties > Permissions > "Is executable", or `chmod +x MsPacMan-Linux-x86_64.AppImage`
2. Choose your disc image in the start window. The program checks it and remembers it.
3. Start the game. Each start takes a few seconds (about two on an M1, three on a Steam Deck), because the program first translates the
   game from your disc image.

**Steam Deck:** in desktop mode, add the AppImage to Steam as a non-Steam game. If your `.chd` lies next to the
AppImage, the game starts directly in full screen, without the start window.

**With [RecompLauncher](https://recomplauncher.com):** the packages contain a `recomplauncher.json`. The launcher asks
for your disc image and starts the game with it; the main settings can be changed on the game's page. Settings and the memory card then lie in the launcher's folder for the
game (`recompdata`), not in the usual one; the two are separate.

**Continue where you stopped:** the game saves itself completely every ten seconds, when you open the menu and when you
quit. "Continue" (or simply the next start) goes on at exactly that point, even in the middle of a level; "Start Over"
begins afresh. The console's memory card works beside it as always. After an update an old point may no longer fit; the game
then starts normally, and the memory card is not affected.

**Save anywhere:** the menu's first tab, "Save", has five places of your own and five earlier points the game keeps by
itself, each with a picture. Choose an empty place to save, a full one to go back there; saving over one and deleting ask
first. Below them are all levels, bonus rounds included: choose one to go straight there. Levels you have not
reached yet are grey, by the same rule as on the screen with the planets; the cheat "All levels open" in the tab Game opens
them all. "Restart level" begins the current
level again, "Start over" begins the game from its opening films. Levels and restart are there while you play alone.

The pictures of the levels are not part of this program. The first time you open the tab in a level, it takes them from your
own disc: a second, invisible run of the game visits each level once, for a minute or two. It works only while the menu is open;
while you play it is stopped completely. Next time it goes on with the pictures that are missing. They are
kept in `levels` beside the saved points; your memory card and saved points are not touched.

Settings, the memory card and the saved points (`states`) are kept here:

- macOS: `~/Library/Application Support/dreamcomp/mspacman/`
- Steam Deck, Linux: `~/.config/dreamcomp/mspacman/`
- Windows: `%APPDATA%\dreamcomp\mspacman\`

## Known limits

- **Nobody has played this port through to the end yet.** The later worlds were only checked in parts, the bosses and
  the ending not at all.
- Saving works on the Mac. On the Steam Deck, saving and standby are not tested.
- Multiplayer was tested with four simulated controllers, not yet with several real ones.
- With random levels or new mazes, a neighboring area can still disappear for about half a second when the game loads
  another one. Without them, one place is known where an area two sections away vanishes early.
- The background of the title screen ends at the sides in widescreen, clearly visible at 21:9.

Test results and open points in detail: [docs/FINDINGS.md](docs/FINDINGS.md).

## Controls

Keyboard: arrow keys, Z X A S = A B X Y, Enter = Start, Esc = menu, F3 = original view, F10 = frame rate.
Controllers work too. The menu shows the symbols of the controller in use (Xbox, PlayStation, Nintendo, Steam Deck).
On PlayStation controllers pressing the touchpad also opens the menu.

Multiplayer, up to four players on one computer: every player needs a controller, in the order they are connected. The keyboard
and the first controller both play player 1. A controller that loses its connection gets its player back when it reconnects.

## Your own music

The game plays its original music from your disc image. Optionally, you can replace it with your own FLAC files;
none are included. The files must be 16 bit, 44.1 kHz, stereo:

- Name them `trackNN.flac`, where NN is the number of the CD track. The songs are tracks 4 to 18; see the
  [track table](docs/PLAN.md#cd-music-measured).
- The optional tag `LOOPSTART` sets the point, in samples, to which the music jumps back when it repeats.
- Put them in a folder `music/` next to the program (not with the AppImage) or in the settings folder
  (macOS: `~/Library/Application Support/dreamcomp/mspacman/`, Linux: `~/.config/dreamcomp/mspacman/`,
  Windows: `%APPDATA%\dreamcomp\mspacman\`).
  If both exist, the one next to the program is used.
- If `dist-music/trackNN.flac` files exist in the project folder, the packaging scripts add them to the package.

In the menu under Sound, the replacement music is the choice called "Soft". It is the default; songs without a
file of their own keep playing from the disc.

## How it works

The port is a static recompilation made with [dreamcomp](https://github.com/cherryduck/dreamcomp): the game's SH-4
code is translated to native machine code; dreamcomp's runtime stands in for the graphics chip, the sound chip and
the disc drive.

The translation runs on your computer. At every start the program reads the game's code from your own disc
image, translates all of it and compiles it in memory; nothing of it is written to disk.

## Building it yourself

Only needed if you want to change the program. Builds run on a Mac with Apple silicon.
Building needs no disc, and the built programs contain no game code or game data.

1. Install the tools:

       brew install cmake ninja shaderc sdl3 molten-vk vulkan-headers vulkan-loader

   Python 3 and Git are needed too.

2. Fetch the engine. This clones dreamcomp into `dreamcomp/` at commit
   `7b1ed596a0d3b23c616ef621de9981a12bad1d18`, applies the 32 patches from `patches/`, fetches the C
   compiler [TinyCC](https://github.com/TinyCC/tinycc) that is built into the program, and builds a shared
   libchdr, which the disc tools for development use:

       scripts/setup-engine.sh

3. Build:

       scripts/build-mac.sh      # Mac app, written to dist/
       scripts/build-linux.sh    # AppImage for Linux and the Steam Deck, written to dist/
       scripts/build-windows.sh  # Windows version, written to dist/mspacman-windows/

   `build-linux.sh` and `build-windows.sh` cross-compile in Debian containers and need Apple's `container` tool.
   The Windows version needs Windows 10 (1903 or later), a processor with AVX2 and a Vulkan driver.

The packages contain no disc image. The program asks for one in its start window. The AppImage
starts the game directly if a matching `.chd` lies next to it. It also runs unpacked (`--appimage-extract`, then
`squashfs-root/AppRun`).

For development, `scripts/extract-disc.sh IMAGE.chd` unpacks your disc to `game/extracted/`. With `-DDREAM_JIT=OFF`
CMake translates the game from there at build time instead. Such a program contains game code: do not distribute it.

`extracted/`, `gen/`, `build*/`, `dist/` and disc images are in `.gitignore`. Keep them out of Git.

### PlayStation 4

[ps4/README.md](ps4/README.md) (in German) describes how to build a package from your own disc for a PS4 that runs homebrew. There the game
is translated while building, because the console runs no code made at run time. The package contains the game: do not
distribute it. Not yet tested on a console.

### Copying to a Steam Deck

    scripts/deploy-deck.sh [deck@steamdeck]

This copies the AppImage and the `.chd` images in the project folder to `~/Games/mspacman` over
SSH. Images with `(EU)` in the name are skipped, because the EU release does not have the matching program
file. Once beforehand, in desktop mode on the Deck, set a password with `passwd` and run
`sudo systemctl enable --now sshd`. Then add the AppImage to Steam as a non-Steam game.

### Tests

    scripts/test.sh [IMAGE.chd]

Runs all checks on the Mac, in a few minutes after the first build. Without an argument it looks for
`Ms Pac-Man Maze Madness (US).chd` in the project folder. If the image or the unpacked levels (see
[Random levels](docs/FINDINGS.md#random-levels-in-the-3d-worlds)) are missing, the checks that need them are skipped.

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
