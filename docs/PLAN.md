# Ms. Pac-Man Maze Madness (Dreamcast) on the Steam Deck

**This is the original plan of 2026-12-21, translated and condensed.** Most of it has since been carried out.
The current status and what is still open are in [FINDINGS.md](FINDINGS.md).

## Goal

- The game runs as a native x86-64 Linux program on the Steam Deck. It starts from gaming mode, without Proton
  and without an emulator interface.
- It is built on a Mac (Apple M1). The Deck only receives the finished program.
- The disc image, the generated C++ code and the finished program are never published or added to Git.

In one sentence: **dreamcomp** translates the game's SH-4 code to C++ once, the result is compiled natively, and
dreamcomp's runtime reproduces the graphics chip, the sound chip and the drive.

## Facts

"Measured" means: checked in the disc image or in source code.

### Disc (measured)

| | |
|---|---|
| Image | `Ms Pac-Man Maze Madness (US).chd`, 375,454,961 bytes |
| SHA-1 of the CHD | `02be617f53f1548fd084f8313eea66d876a062ef` |
| Product | T1404N, V1.000, USA, 2000-10-12 |
| Program file | `1ST_READ.BIN`, 1,375,232 bytes, not scrambled |
| SHA-1 of the program file | `b7aa7007cb4646f0fdb9d779f1acf8a082e93ce9` |
| Other files | `DATA0.BLT` (34.7 MB, game data), 12 Sofdec videos `A_A.SFD` to `L_A.SFD`, `MANATEE.DRV`, `STREAM.MLT`, `WARNING.DA` |
| Tracks | 1 and 3 data, 4 to 18 audio, 19 data (2 is the usual audio track in the CD area) |
| CHD compression | `cdlz`, `cdzl`, `cdfl` (the audio tracks are FLAC-compressed) |

### Program (measured)

- **Link address `0x8C010000`**, not `0x0C010000` as in the dreamcomp template: 16,555 pointers with `0x8C` against
  29 with `0x0C`. With the wrong value the translator misses many functions.
- No other code files were apparent. Whether `DATA0.BLT` contains code was still open.
- Code runs from about `0x8C010000` to `0x8C10xxxx`, followed by data. The block from `0x8C150000` contains many
  pointers and was not yet understood.
- Libraries: Kamui2 16.3.4.0, sd 2.02.02, gdFs 1.09, Sofdec (mwSfd 2.28), ADX 5.76. No Windows CE.
- The code uses PVR DMA (`0xA05F7C00`), channel 2 DMA (`0xA05F6800`) and the MMU register `MMUCR`.
- Save file on the VMU: `MSPACMMM.SYS`.

### CD music (measured)

At `0x8C156784` the game has a song table that maps songs directly to CD tracks:

| Track | Song | Track | Song | Track | Song |
|---|---|---|---|---|---|
| 4 | Cleo 1 | 9 | Crystal 2 | 14 | Pier Pressure |
| 5 | Cleo 2 | 10 | Halloween 1 | 15 | Win |
| 6 | Pac Ping 1 | 11 | Halloween 2 | 16 | Lose |
| 7 | Pac Ping 2 | 12 | Bonus | 17 | Pac Battle |
| 8 | Crystal 1 | 13 | Mesmerelda | 18 | Tally |

At the time, dreamcomp only acknowledged the CD audio commands and played nothing (`CMD_PLAY` to `CMD_SCAN` in
`engine/runtime/src/hle/bios.cpp`; the CD input in `mixer.cpp` was fixed at 0). Without an addition this music
would have stayed silent. That was true of all three variants of the framework that were checked.

### Steam Deck (from other people's reports, not yet checked on a device)

SteamOS 3.7 and 3.8 ship glibc 2.41, the same version as Debian 13. A program built on Debian 13 should
therefore fit the system.

## Decisions

| Question | Decision | Reason |
|---|---|---|
| Framework | dreamcomp, branch `linux-ecco` by `cherryduck`, commit `7b1ed596a0d3b23c616ef621de9981a12bad1d18` | Has Linux fixes, split code for fast builds, handling of the `0x8C` link address and a switch for cross builds. According to that project, Ecco (also Kamui2) can be played through with it on Linux. |
| Second source | `ch1ppyone/shuffle-recomp`, commit `cd22735578415356f6b4a36787b89cf8cfb33094` | Has fixes that `linux-ecco` lacks, and runs on Apple silicon. |
| Development | Build and test natively on macOS first | Short cycle: build, start and look on the same machine. |
| Deck version | Cross build in a Linux container on the Mac: ARM Debian 13 with an x86-64 compiler | The compiler runs natively on the M1. x86 emulation would be much slower. |
| Container program | Apple's `container`, with `colima` as fallback | A single package. The Containerfile works with both. |
| CD music | Write it from scratch, use `katana-recomp` only as a description | The behavior is documented there. Own code avoids mixing licenses (Apache-2.0 and GPL-2.0). |

Rejected:

- **Building on the Deck:** not needed, since the Mac does it.
- **The PS1 version** (`adumah/MsPacManMazeMadnessRecomp`): according to that project it runs at 60 fps on a Deck with
  CachyOS, but it needs the PS1 disc. It remained plan B.
- **Full decompilation:** orders of magnitude more work, and not needed for the goal.

## Stages

| Stage | Content | Done when |
|---|---|---|
| 0 Project and tools | Install packages, pin dreamcomp, build the engine without a game | The engine tests pass on the Mac |
| 1 First start on the Mac | Write `game/mspacman.toml`, verify the disc and extract the program file, build, run 1,800 frames without a window, then with one. Afterwards decide: continue, plan B or stop | A picture of the game appears, or the exact point of failure is known |
| 2 Translate all code | Add missing functions and relocated code blocks with `--suggest-config`; take over single fixes from shuffle-recomp where needed; compare with the interpreter | Title, menu and first level run for 20,000 frames without untranslated calls |
| 3 Early test on the Steam Deck | Container build, check the libraries, copy to the Deck, compare graphics lists between Mac and Deck. Deliberately before music and polish | The first level runs on the Deck and the frame rate is measured |
| 4 CD music | Playback, pause, seek, stop and repeat; correct drive status; mix the CD input; read ahead from the image; tests without game data | All 15 songs play in the right place and repeat cleanly, and pause and volume work |
| 5 Fully playable | All worlds and the ending, all multiplayer modes, saving, all 12 videos, graphics compared with Flycast, sound | The game has been played through once on the Deck |
| 6 Polish for the Deck | 1280 × 800 full screen, controls without mouse and keyboard, vibration, standby and wake-up, steady frame rate, battery and fan, setup as a non-Steam game, saves outside the program folder, final version without interpreter if no gaps remain | The game can be started, played, interrupted and closed from the couch |

Later, optional: a Mac app to double-click, higher resolution when docked, texture packs.

## Risks

| Risk | Consequence | Countermeasure |
|---|---|---|
| The framework is young (since October 2026) and its author has not tested it on the Mac | Build errors, unknown gaps | Pinned commits, shuffle-recomp as a Mac template |
| Two variants of the framework drift apart | Conflicts when taking over fixes | Take over only single fixes that are needed, and document them |
| Mac and Deck versions compute slightly differently | Bugs on one device only | Compare the graphics lists of both devices from stage 3 on |
| dreamcomp is not confirmed on a real Deck anywhere | Performance unclear | Early test in stage 3 |
| Little memory and disk space on the build machine | Aborted builds | Split code, fewer parallel jobs |

## Sources

- dreamcomp: <https://github.com/danielgomesvieira2000/dreamcomp>, Linux branch: <https://github.com/cherryduck/dreamcomp/tree/linux-ecco>
- Base engine: <https://github.com/phobos665/dream-recomp>
- Ecco (Linux template): <https://github.com/cherryduck/ecco-the-dolphin-defender-of-the-future-recomp>
- Sonic Shuffle (Mac template): <https://github.com/ch1ppyone/shuffle-recomp>
- CD audio description: <https://github.com/CodaLilitari/katana-recomp/blob/main/docs/gdrom.md>
- PS1 version: <https://github.com/adumah/MsPacManMazeMadnessRecomp>
- glibc on SteamOS: <https://github.com/varnholt/dynablaster_revenge_sdl/pull/153>
