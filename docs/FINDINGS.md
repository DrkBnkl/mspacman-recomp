# Status and findings (2026-12-25)

## Status
- **macOS (M1):** runs. `scripts/build-mac.sh` creates `dist/Ms. Pac-Man Maze Madness.app`.
- **Linux, Steam Deck** (2026-12-25): `scripts/build-linux.sh` creates the AppImage `dist/MsPacMan-Linux-x86_64.AppImage`, which needs glibc 2.36.
  Tested in an x86-64 Debian container (Rosetta, software Vulkan). An earlier version, still a folder, was played on a real Deck.
- **RecompLauncher** (2026-12-25): the packages contain `recomplauncher.json`. With `RECOMPLAUNCHER_DATA` set, settings, memory card,
  key bindings and graphics cache (`cache/`) go to that folder. The launcher writes `settings.ini` as `key=value`; the game reads it. A wrong
  disc ends with exit code 20 there, 3 otherwise. Checked by hand in the launcher's way, not with the launcher itself.
  `AppRun` is the last entry of `start.program` because the website looks for the listed names inside the AppImage; with it,
  version 0.2.2 passes the website's check for all three systems.
- **Windows** (2026-12-24): `scripts/build-windows.sh` creates `dist/mspacman-windows/`, cross-compiled with mingw-w64. Checked under Wine
  only: 3,500 frames from the title to the first level have the same checksums as on the Mac, and the start window and the opening videos
  appear through software Vulkan. Not tried on a real Windows machine.

## Tested (automatic key sequences, Mac)
- Videos, title, options, globe world, first level (Cleopactra) with dialogs, ghosts and pause menu,
  multiplayer against computer opponents, classic arcade machine.
- Multiplayer with four simulated controllers (SDL virtual joysticks, 2026-12-26): Dot Mania, Ghost Tag and Da Bomb up to the winner screen,
  all four maps, computer opponents, pause, rumble per player. Each controller only moves its own character. Pulling out and reconnecting
  controllers, also four of the same model and two at once in another order: everyone gets their player back, the game pauses each time.
  Two of the same model without serial numbers that are away at the same time get their places in the order they come back.
- Real time, 3,700 frames: median 16.66 ms, p99 22 ms, 0 audio dropouts, about 6 ms of computing time per frame.

## Open
- The game has not been played through: later worlds, bosses and the ending have not been checked. Several real controllers have not been tried.
- Saving and loading work on the Mac (see the test pass below). A full or missing card and saving on the Deck are not tested.
- Standby and wake-up on the Deck are not tested. Frame times there were only measured without a visible picture and only at the start of the game.
- `dreamcomp/tools/audit.py all`: seven changed engine files are missing from `dreamcomp/docs/engine-changes.md`.
- Widescreen: the backdrop of the title screen ends at the sides, barely visible at 16:9 and clearly visible at 21:9 (black).

## Translation at start (2026-12-24)
The program no longer contains translated game code. At start it translates the boot file from the player's disc and compiles it in memory with TinyCC
(patch 0022, described in `dreamcomp/docs/start-time-translation.md`). The version before, translated at build time, was the reference:
- 3,500 frames, title to first level: the checksum of every frame is the same on the Mac, under Linux (container) and under Windows (Wine).
- Without checksums, stopped at frames 1,300, 2,000, 3,400 and 3,500: same sound RAM, same audio output, same run report; at 2,000 and 3,400 also
  compared and the same: all 16 MB of main memory.
- The translator's output is unchanged by the changes made for speed (all generated files identical).

| 3,500 frames as fast as possible, M1 | Computing time |
|---|---|
| translated at build time, clang `-O1` | 16.3 s |
| translated at start, first attempt | 56.7 s |
| task switches jump over the generated frames instead of unwinding them, RAM access without a call | 30.1 s |
| waiting loops skipped | 12.4 s |

- Task switches: 88 per frame. A C++ exception through code that belongs to no loaded file costs about 40 microseconds on macOS.
- Waiting loops: per frame the game asks about 60,000 times whether the next frame has begun (0x8C03B81A) and about 10,000 times whether a
  CD command is done (0x8C0FAA84, 0x8C0FAD0E). Only a device can change the answer, so all rounds up to the next device event are
  accounted for at once (`wait_frame`, `wait_status` in `src/mspacman.cpp`). With `--write-hash` every round runs.
- Later levels, reached through the level selection with "All levels open" (2nd, 5th, 10th, 13th, 15th and 19th after the first): at least 1,300
  frames in each give the same main memory, sound RAM, audio output and run report as the version before. At the 10th the new version
  needs about 20 % more processor cycles (81 instead of 67 billion for 5,300 frames), still more than three times faster than real time.
- Start: 2.0 s on the M1 (analysis 0.9, compiler 0.9), 3 s in the x86 containers. Not measured on a real Deck or Windows machine.

## Test pass (2026-12-23, Mac)
`scripts/test.sh` repeats the identical runs, the comparison with the build without our changes, and all unit tests (about 70 s after
the first build). Cross-check: with the old bug (0.9999998) it reports two errors, first differing frame 1198. Not included: the build
without the interpreter, the comparison with the interpreter, F3 in a level, loading, the Deck.

Measured with `--write-hash`, `--rtc-seed 1000000`, fixed keys, 6,000 frames: title, globe world, start of the first level.
- Two identical runs: same checksums, in the game and in the demo. 0 untranslated targets, 0 accesses to unmapped memory.
- Build without the interpreter (`DREAM_DEV_INTERPRETER=OFF`): runs, same checksums. This says nothing about later worlds.
- Interpreter against translation (without our changes, 5,000 frames): five screenshots are the same. The checksums per frame differ,
  by at most 1,622 write accesses out of 1.7 billion; presumably the frame change falls at a different point.
- "Play all original" was not bit-identical to a build without our changes (`[hooks]` empty): at 4:3 the squeeze for widescreen was
  0.9999998 instead of 1. Fixed. Identical since then, even with all helps and extra levels switched on.
- The port now loads and draws neighboring areas only in widescreen. F3 in a level, back and forth twice: no errors.
- Loading with a copy of an existing memory card: the saved game (6 lives, 1 star, 0:07:31) is correct, the card is unchanged.
- The 19 patches that existed then, applied to 7b1ed59, gave exactly the state of dreamcomp in use. Engine tests 5 of 5, one skipped (dcdisc.pytest).

## Widescreen
- The game shows more at the sides, nothing is stretched. The shape follows the window (4:3 to 32:9); in the menu,
  Aspect has "Original" for 4:3. Test with a fixed shape: `-- --aspect 21:9`.
- 0x8C075580 applies the perspective to the camera matrix. A hook then squeezes the X row of that matrix; the
  visibility checks (0..640, after projection) move along with it. See `src/mspacman.cpp`.
- On-screen displays lie at 1/w 0.9 to 1.0, the 3D world below 0.004: this is how they are recognized and corrected.
- Videos, loading screens and the classic arcade machine are 4:3 pictures and stay that way, with bars.
- Tested: title, globe world, first level, dialog, pause, multiplayer, arcade machine in 16:9 (partly also 16:10 and
  21:9); Deck package in the container at 1280x800: full screen, the picture adjusts to 16:10. 32:9 has not been looked at.
- Full screen on the Mac accepted no keys (3440x1440): full screen moved to its own desktop space, and in the process a
  menu bar program took the keyboard focus; the menu stayed open and the game kept running. With
  `SDL_HINT_VIDEO_MAC_FULLSCREEN_SPACES` = 0 the borderless full screen stays on the desktop and the focus stays too. The switch is
  read when SDL's video part starts, so it is also set in the start screen. Measured with real macOS key events; input
  through `DREAMCOMP_OVERLAY_KEYS` and `--press` bypasses the focus and does not find such problems.

## Trampolines on wooden planks
- Planks, trampoline and dot shadows are translucent surfaces. The Dreamcast sorts them per pixel, while the
  renderer compared only one average value per triangle: half of the ring disappeared under the planks.
- Place to check: first world, second section, planks to the right of the square with the flower boxes.

## Memory addresses (US)
- Energy 8C2405C0 (byte, full 0x46), lives 8C23ED08, path node of the character 8C240578, next one 8C24057C.
- Full energy: 16 bits at +22 of pointer 8C23EEE8 (60 in the first level). Displayed energy 8C23B134.
  8C156C04 is not 0 while the self-running demo is active. Clock 8C152648, 300 per second, also runs during pause.
  Current main task 8C15265C: 0x8C0B5B20 in a level, 0x8C0B4940 pause menu, 0x8C0C64A0 options.
- Helps and cheats (menu Game, off by default): energy is lost only in 0x8C0AFBE0 (r4 = damage, 5/4 of it is
  subtracted). The hook there halves or removes the damage, unless it costs the full energy.
  "Energy recovers" gives back one point every 450 ticks of the clock, but not during pause. None of this has any effect in the demo.
- Endless lives: `on_vblank` in `src/mspacman.cpp` only takes back losses. The game subtracts the life only after the character has been removed from the level (8C240574 invalid). Player 1 only.
- Level selection (globe with the planets, task 0x8C0D0A40): table 0x8C156940, 28 bytes per level, entry 2 is the first one.
  +4 world and section, +8 and +12 times, +16 stars required (-1: four gems), +24 points. Saved game (pointer 8C23EEE8):
  +20 current level, from +24 16 bytes per level (three stars, "completed", time, points). 0x8C09BBA0 records the completion there.
- "All levels open": paging on checks "completed" of the level shown, starting checks the number of stars. Only these queries get
  a different answer; the saved game is not touched. Tested: seven levels started, +20 is correct each time, the card is
  byte-identical afterwards, and without the cheat everything stays locked. Not tested: finishing a level chosen this way and saving.
- A path node has 20 bytes: x, y, z, type, four neighbors (up, left, down, right), flags, value.
  Area header in 8C240574, nodes from header + 0xE4.

## Helps and vibration: measured
- Real ghost hits (demo with the demo flag switched off), energy after four hits: normal 60, 48, 42, 36, 30;
  Half damage 60, 54, 51, 48, 45; Endless stays at 60. The display follows each time. Falls have not been reproduced.
- The game itself supports vibration (0x8C0D1400, switch in the pause menu, on by default): one pulse per hit with
  strength 5 of 7. It is off in the demo. dreamcomp read the frequency as whole instead of half hertz, so the pulse
  lasted only 66 instead of 125 ms. This has not yet been felt with a real controller.

## Random levels in the 3D worlds
Built in: menu Game, Random levels (Off, 1 to 12), `src/random_levels.h`. Same number, same mazes. The level is rebuilt
directly after loading (`0x8C0B9220`), before characters and dots are placed; multiplayer maps and the demo stay as they are.

- Section (pointer `0x8C240574`): number of fields +0xC0, junctions +0xC4, fields from +0xE4 at 20 bytes each: x, height, z, special type,
  neighbors (up, left, down, right; -1 = none), flags (8 = junction), number of the junction. Grid 148.
- Route table of the ghosts: pointer +0xE0, per junction {field, pointer to row}; per target junction one byte with the direction of the
  first step (0 to 3, 255 = none). 826 of 826 entries of one maze are shortest paths.
- Level object (pointer `0x8C23C248`, switches between two loaded ones): number of dots in the whole level +0x1C, vertices
  +0x20/+0x24 (8 bytes), items +0x5C/+0x60 (24 bytes), dots +0x54/+0x58 (20 bytes: x, height, z, state, pointer to the
  drawn record, which has the position from +12; type from +16, 2 = power pellet). Sectors from +0x90 at 200 bytes each, containing 18 surface lists
  (count, offset) with 56 or 44 bytes per entry, each starting with four vertex numbers.
- `0x8C23B180` remembers eaten dots per area by running number (at most 160), not by position.
- Solvability: a corridor is removed only if both ends stay connected through free fields; dots move only within
  their free area, with a distance of 100 (otherwise the game counts two as one and the door stays closed).
- Sections with blocks that can be pushed or destroyed (textures `B_BLK1`, `ICE_BLK`, `BRKBLK*`) stay completely original.
- Of 215 path networks, 24 get closed corridors; the others without blocks only get different dot positions.
- Check without the game: `scripts/extract-levels.py DATA0.BLT work/levels`, then `tests/random_levels_test.cpp` (the command is
  given there). 215 networks with 100 seeds each: every dot reachable, 0 errors.
- In the game with a self-running test character: 13, 28, 33 and 3c cleared in the first section; 22 except for 2 dots, which it does not
  reach in the original either. No level has been played to the end.
- 76 functions from later worlds that had not been translated before were found in the process and are now in the TOML file.

## Data formats: textures, models, animations
Found for the neon look, which existed until 2026-12-22. It has been removed again; the game keeps its own pictures.
- After loading, the game converts every textured surface (56 bytes): colors through the table `0x8C17AD70`, picture number +44,
  pointer to eight floating-point numbers (u, v) at +48.
- The game recognizes mud (`MUD2`, `FMUD*`) by the surface: `(word +24 & 0x21000000) == 0x20000000`; `0x8C0CD860` then halves the speed.
- Water is a sequence of 14 to 49 pictures (`BG001` to `BG032` is the Nile). The level's picture list names only the first one.
- Texture list of the level: count +0x44 (correct in all 188 files), offset +0x48, 12 bytes each: name, pointer to the
  entry in the directory, which has the number in **16** bits from +12. Surfaces `0x8C175B94`, 32 bytes: width +12, height +16,
  length +20, format +24 (0x04000000 = stored by rows instead of twiddled), address +28; pixels ARGB1555.
- Model: header [0]=3, [5]/[6]/[7] number of triangles without texture, quads, triangles with texture, [9] points, [22] offset of the points
  (8 bytes, 16 bits, y pointing down), [23] texture names, [24] materials (12 bytes), [25] faces (36 bytes: type, material, 4 points,
  4 UV, 4 colors).
- Animation: [0]=2, [1] power of two, [2] points, [3] frames, [4] textures, [5] poses, [6]=36, [7] offset of textures, [8] offset of
  poses; frame 44 bytes (pose, subframe, fraction/4096, pose A, pose B, 8 texture swaps), pose: bounds, then 3 bytes per point.
- Characters register in `0x8C075F00`, table `0x8C17B0A8`, 30 slots of 40 bytes: name, model +4, eight animations +8. The
  pursuers share one animation. Textures by name: directory `0x8C23ECFC`, count +4, from +16 24 bytes each.
- World 16 (snowmobiles) has no path network; `0x8C0B9220` never runs there. World 36 (boss) has no level surfaces.
- In worlds 07, 16 and 36, 14 translated functions were missing. They are in the TOML file.

## New mazes (step 1 of the giant levels)
Menu Game, New mazes (Off, 1 to 12), `src/new_maze.h`: where a main maze consists of simple blocks, a completely new one
of the original size is created. This affects 16 of 215 networks; the others stay as they are or follow Random levels.
- The data lies in memory that the console does not have: `DcMemory::expansion` from 0x94000000.
- Floor and walls keep the textures of the world.
- Check without the game: `tests/new_maze_test.cpp`, 30 seeds, 466 runs, 0 errors. In the game: start of worlds 2B, 33 and 43.

## Giant levels: plan
**Postponed** (2026-12-22). Step 1 is finished, see above.
Long-term goal: a large maze of our own that can certainly be solved. Known limits: at most 160
remembered dots per section (`0x8C23B180`), junction numbers in the route table in one byte, positions in 16 bits with grid 148 (an edge
length of around 440 fields). Order:
1. Create a completely new maze of the original size (floor, walls, path network). Done.
2. Measure how many fields, dots and surfaces the memory and the drawing routine can take.
3. Grow, first within one section, then as several connected ones. Where a limit gets in the way, extend the game there.
4. Solvable by construction: first one connected path through all fields, then only shortcuts; keys and switches
   always before their door. After that, the same test as above checks every seed.
5. Ideas from Pac-Mania: jumping over ghosts at the press of a button, large scrolling mazes, later jumping ghosts.
   Open: whether the existing jump from the trampoline (animation 3) can be triggered freely.

## Pac-Man as the player character
Menu Game, Play as Pac-Man, `src/pacman_player.h`. Switches at once, in both directions.
- Models have two letters. Ms. Pac-Man is `MC` (entry 0300, always loaded, 212 points, 11 animations), Pac-Man is `PM`
  (118 points, 2 animations) and exists only in the eight multiplayer maps, e.g. 4B01. Table `0x8C17B070`: base model +4,
  animations from +8. The animations move points, so they only fit their own model.
- When the textures are loaded (`0x8C067040`), his model takes the place of hers, and his three pictures replace MSP_BW, MSPEYEA and MSP_SML.
  The port reads the data from the disc at run time.
- He has animation 2 (running) himself; everything else becomes standing: no waving, no staggering when hit. Films, voices and
  pictures in the menus still show Ms. Pac-Man. Multiplayer maps stay as they are.
- Tested: eight worlds with the test character, hits and death, with random levels, switching in both directions, one multiplayer map.
- The test version jumps to later worlds by overwriting the level list (`0x8C1279E4`). If Pac-Man is off while doing so, it reports
  accesses to unmapped memory; the program without the jump reports none, with and without Pac-Man.

## Neighboring areas (flicker at the level boundaries)
Reported: backgrounds at the boundaries of a section flicker. A level consists of sections; the current one
and **one** neighbor are loaded. In widescreen, both neighbors are often visible: one appeared late, the other disappeared.
- Two slots `0x8C18B9EC` and +0x57828, active `[0x8C151FF0]`; state `0x8C23B514` / `0x8C23BB9C`: +8 identifier (world << 16 |
  section), +1224 0 = ready, 32767 = loading, -1 = empty. `[0x8C242B0C]` = show neighbor. Loader `0x8C0B6F80`, takes 7 to 16 frames.
- Loading happens at points on the path that were chosen for 4:3 (`0x8C0E1680` next, `0x8C0E16C0` previous, script `0x8C0E2A80`).
- Position in the world: level object +12924+20 (3 x 32 bits). Pixel = 320 + 320 x/w, 260 + 320 y/w. Textures apply per world.
- Remedy `src/neighbours.h`: the first neighbor is loaded right at the start of the level. Of the section that the game gives up,
  a copy stays in the expansion memory and is drawn as well. If it is missing, the port quickly loads the section in between.
  The copy does not show characters and moving parts. Sections that lie inside each other stay as the game shows them.
- Copy only when all surfaces have been converted (+48 is a pointer), otherwise drawing reads unmapped memory.
- The copy also takes along what its surfaces point to: texture coordinates (+48, 32 bytes per surface) and, for animated pictures
  (`word +24 & 0x04000000`), the picture sequence (+44: count, then pointers). The game puts both at fixed places per slot and
  overwrites them at the next load. This was missing until 2026-12-23: wrong pieces of pictures at the edge (3c-08), and in 7 of 180
  sections up to 10104 accesses to unmapped memory. Afterwards 0 in six of them; the seventh (46-01) was only caused by the test jump.
- Tested in worlds 28, 10, 22: real neighbor against copy 0.000 % picture difference; without a neighbor up to 17 % is missing.

## 393 dots in the first level
Reported: that many could never be found. Counted in the level data 0a01 to 0a0d: 1 + 95 + 24 + 47 + 85 + 22 + 35 + 84 = 393, none
twice, each on the path network. Easy to miss: the starting section has exactly one, to the right of the start. 0a0b (16 + 19) and 0a0d
(41 + 43) each consist of two mazes without a connection in the path network. Actually eaten by the test character: the first 96.

## Comparison with the PlayStation version
Read on 2026-12-22 from the European PlayStation version (SCES-03085, PAL). Only files were compared, the PS game was not run;
frame rate and loading times were not measured. Result: the Dreamcast remains the right base.
- Picture: PS 512x240 (values in the program code), Dreamcast 640x480. Textures: directories with the sizes are mostly the same in samples.
- Videos: the same 12, both 320x240 at 15 frames/s, less strongly compressed on the Dreamcast.
- Level music: PS 22050 Hz mono ADPCM at the end of each world package (16-byte header, then SPU blocks), Dreamcast CD tracks. Eight blocks
  checked, the same pieces (tracks 4, 6, 7, 9, 10). PS CD tracks 2, 3, 4, 5, 6 correspond to Dreamcast tracks 17, 13, 16, 12, 14.
- Mazes: 209 of the 215 path networks (almost) the same. Clearly different: 100c, 1308, 2203, 3909, 3c07, 3f0a. All 8 multiplayer maps the same.
- Models and animations: all 193 of the Dreamcast are the same byte for byte. PS texts in 5 languages, including German.
- Only on the PS: about 60 path networks and 119 model and animation files, some of them probably older or duplicate versions. In world 3C
  six more mazes (entries 333 to 338), some with arcade textures (`RARC*`). Whether the game shows them is open.
- Structure: `DEMO.PAC` is uncompressed. Load table in `MAIN.EXE` from 0x800EC054, 726 entries of 8 bytes: minute, second, sector
  (BCD, from the start of the file, 75 sectors per second of 2048 bytes each), 0, then the length in 32 bits. World list from 0x800F9DD4 (step 16):
  number of the texture directory, then textures, from +4 the sections. Example: world 0A = 15, section 0a01 = 19.
- Path networks and models have the same format as on the Dreamcast. So the extra mazes could presumably be taken over.

## CD music
- The game asks for the drive status directly after PLAY. If it already said "playing", the first
  teleporter stopped the music and never started it again. Now the drive is busy for 0.25 s first (seek).
- Track 4 (first level, 107 s) itself contains about 2.5 s of silence at the repeat point; this is not a bug.

## Replacement music and softer effects
- A file `trackNN.flac` replaces CD track NN; the optional tag LOOPSTART is the loop point in samples. Any
  FLAC file (16 bit, 44.1 kHz, stereo) works. The port looks for `music/` next to the program, then in the
  settings folder. The packaging scripts pick up `dist-music/trackNN.flac`. No music is included.
- The game mixes all effects itself and plays them as one stream on two AICA voices (loop end 2048).
  Videos use a different one (8192). Single effects can therefore only be replaced in the game's
  software; what is softened is the whole stream: low-pass 3.2 kHz, compressor from -26 dBFS.
- Measured in the first level: effect peaks 0.44 instead of 0.94, effects around 11 dB below the music (before, about equally loud).
- Menu, tab Sound: Music (Off/Original/Soft, where "Soft" is the replacement music), Sound effects (Soft/Original), each with its own volume control.

## Sound effects: pitch and duplicates

Reported: effects in the first level repeat constantly and lie on top of each other. The translation
computes correctly; the flaw is in the original code of the Dreamcast version:

- Mixer 0x8C0FE300, pointer 0x8C25BA10: +4 rate (11025), +12 voices (8), +16 table with 84 bytes per entry. Fields: 0 flags
  (2 loop, 8 ADPCM, 16 active), 4 mixing routine, 8 data, 12 length, 20/24 volume, 28/32 position, 36/40 step size,
  44 handle, 48 rate. Start 0x8C0FDD00, end 0x8C0FE260.
- 0x8C0E89A0 and 0x8C0E89E0 play an effect with a pitch (0x1000 = normal). Dots: random 0x17xx to 0x23xx,
  hits: rising from 0x12D0 to 0x3EE0. The function for this, 0x8C0E8F40, is empty, because the ADPCM mixer
  0x8C0FE520 ignores the step size. Result: always the same sound, 26 frames long, restarted every 6 frames.
- The lock against duplicate starts (0x8C0FDE2C) compares the step size with the rate and never takes effect.
- Remedy (hooks in src/mspacman.cpp, only with effects set to "Soft"; "Original" stays bit-identical): the pitch works, the same
  sound plays only once (the old one fades out in 12 ms, provided the new one gets a voice), simultaneous starts count once.
- Measured: at most 2 identical voices at the same time (only while fading out) instead of 6. The port's own ADPCM mixer
  matches the original at normal pitch in 1050 of 1050 blocks.

## Changes to dreamcomp (commits saved as patches/)
1. Translator: a delay slot that is already a block of its own was written twice (0x8C0BA95C).
2. Graphics: stride textures read the row pitch from TEXT_CONTROL (proposal 12 from
   danielgomesvieira2000/dreamcomp). Without this the Sofdec videos were torn into stripes.
3. CD music: PLAY/PAUSE/RELEASE/SEEK/STOP/GETSCD, timing from the AICA samples, mixing through
   output controls 16 and 17. The game starts track 12, for example, with repeat 15 (endless).
4. SDL before 3.4 does not have SDL_LoadPNG_IO: guarded.
5. CD music: seek after PLAY (see above).
6. Widescreen: `fit_pictures` (full-screen pictures stay 4:3) and `group_gap` (text made of triangles) in the HUD rule.
7. Replacement music for CD tracks, softened effects stream, separate volumes (see above).
8. Widescreen: `tiled_fades` (fades made of four tiles fill the picture); beside fitted full-screen pictures it stays black.
9. Translucent triangles are compared where they overlap (see "Trampolines on wooden planks").
10. Scanlines: menu Graphics, off/light/medium/strong.
11. `PortInfo::cheats`: the port's switches in the menu Game.
12. Toy look: menu Graphics, Look (Original/Miniature/Toy), see below.
13. Original view: F3 or pressing the right stick switches the picture (and sound) to the state of the console and back.
    Your own settings stay saved. Its scope is set in the menu Game.
14. Settings: one line per value, left/right changes it at once, no Apply any more.
15. Vibration: frequency in half hertz (see above).
16. Toy look: gloss and glow no longer brighten black. Eyes and bow used to take on the color of the floor,
    so Ms. Pac-Man looked transparent (eyes 5E2C22 before, 22120F now; original 000000).
17. `PortInfo::Cheat::steps`: a line with Off and numbers instead of a switch.
18. `System::disc`: the inserted disc, so that a port can read files itself.
19. `DcMemory::expansion`: a port's expansion memory from 0x94000000.
20. Toy look: strength in four steps (`look_strength`), menu text stays sharp (`look.flat_text`), characters made of
    translucent discs get their own depth (`solid_depth`).
21. Full screen on the Mac without its own desktop space (focus, see Widescreen). The menu no longer draws twice when it opens:
    `Overlay::draw` is now only there for screenshots from test sequences.
22. Screen effects (`screen`, eight kinds), curved glass and a TV or arcade frame, all computed in the output shader.
    Strengths redone on 2026-12-23, based on the presets of crt-guest-advanced, crt-aperture, crt-geom and crt-lottes (mask 0.3,
    glow around 0.08, curvature 0.03 and 0.04): curvature 0.012 and 0.03 instead of 0.035 and 0.09, less at the sides in widescreen. Average
    brightness of the colored tube effects at 1440 lines is 93 to 100 % of the picture without an effect. Below 1000 lines the mask uses 2
    instead of 3 pixels. "VGA monitor": fine 480 lines from 1200 lines up, below that only the mask.
23. `play_original`: everything as on the console, helps and extra levels off too. Your own settings stay saved.
24. Original view: also swaps Pac-Man for Ms. Pac-Man (`Cheat::picture`). On the Steam Deck a mouse click counts too,
    which the right pad sends depending on the Steam layout. Two events within 0.2 s count as one.
25. Toy look: focus on the character (`look.subject`), stars in the sky no longer count as text (see below).
26. The open menu pauses the game (`guest_paused`); the still picture shows changed settings at once.
27. Audio buffer: it started empty and filled at only 0.5 % (7 samples after 6 s, 2400 of 3072 after 35 s); every hitch caused a crackle.
    Now it starts full, also after a pause. `DREAM_AUDIO_TRACE=1` shows the fill level and dropouts.
28. Translation at start (`DREAM_JIT`), see above.

## Toy look
- Everything with 1/w >= 0.2 is on-screen display (points, compass, energy, text), also in the opaque list. The world
  is drawn without it and filtered, then the displays are drawn sharply on top. Pictures without a 3D world are not touched.
- The camera looks down at the same angle in all measured scenes: "up" is (0, -0.573, -0.819) in view space, focal length
  1.45 picture heights. The character stands 750 to 785 units away.
- The focus is on the field on which the character stands (8C240578, computed through the camera). Before, it was on the first
  translucent disc in the middle of the picture: that could be crystals, fruit or sparks, and the focus jumped from frame to frame
  (seen in 19-04 and 33-03). If the character is not in the picture, the middle of the picture still applies.
- The look recognizes menu text by many small parts at one depth. The 200 stars above the China worlds are that too, but
  only 2 pixels each; they lay in front of the houses. So only what also has parts of 4 pixels or more counts (text: from about 8).
- Measured on the M1 at 1707x960, time from submission to the finished picture: Original 1.4 ms, Miniature 4.6 ms, Toy 5.1 ms.
  At 3413x1920 (resolution 4x): Original 3 to 5 ms, Toy 9 ms; the soft intermediate pictures do not grow beyond 1080 lines.
  Not yet measured on the Steam Deck. With in-between frames (display above 60 Hz) the cost occurs twice.
- Strength (menu Graphics, Model effect): Light is the previous look; Medium (default), Strong and Extreme continue in
  equal steps: narrower range of focus, blur up to 2.2 times as large, deeper contact shadows, and from Medium on also
  shadows cast by a lamp (16 steps through the depth image), more contrast, darker corners. Computing time of the steps: not yet measured.
- Flicker (second difference of consecutive frames while running): Original 15.3, Miniature 11.5, Toy 7.0.

## Notes
- Hooks at the exit (`@exit`) do not run if the function switches tasks in between and is continued later.
- Katana copies four interrupt routines below the load address, see `[[relocations]]` in the TOML file.
- 40 computed jumps have no recognized jump table. The built-in interpreter runs targets in them;
  frequent ones are listed under `[functions] extra`. `scripts/merge-suggestions.py` adds new ones.
- Debian's SDL3 is tightly bound to libsndio, which does not exist on SteamOS. That is why the container builds SDL itself.
