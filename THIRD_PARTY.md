# Third-party components

This repository contains none of these components, except that `patches/` holds changes to dreamcomp. They are
downloaded or taken from the system when you build. This list is a summary; the license texts that come with
each component are what counts.

## dreamcomp

| Component | License | Where it comes from |
|---|---|---|
| [dreamcomp](https://github.com/cherryduck/dreamcomp) | GPL-2.0 | cloned by `scripts/setup-engine.sh` |
| dream-recomp (the engine, in `dreamcomp/engine/`) | GPL-2.0 | part of dreamcomp |
| Flycast (portions, via dream-recomp) | GPL-2.0 | part of the engine |

The port links dreamcomp. That is why this repository is licensed under GPL-2.0 too. The patches in `patches/`
are changes to dreamcomp and are under the same license.

## Compiled into the program

| Component | License | Where it comes from |
|---|---|---|
| libchdr | BSD-3-Clause | submodule of dreamcomp |
| LZMA SDK 26.02 (via libchdr) | public domain | part of libchdr |
| miniz 3.1.2 (via libchdr) | MIT and public-domain (Unlicense) notices in the source | part of libchdr |
| Zstandard 1.5.7 (via libchdr) | BSD or GPL-2.0, at your choice | part of libchdr |
| dr_flac 0.13.4 (via libchdr) | public domain or MIT-0, at your choice | part of libchdr |
| toml++ | MIT | part of dreamcomp |
| [TinyCC](https://github.com/TinyCC/tinycc), commit `09f3b967` | LGPL-2.1 | fetched by `scripts/setup-engine.sh`; changed on 2026-12-28 by `dreamcomp/engine/jit/tinycc.patch`; compiles the translated game in memory at start |
| RmlUi 6.3 | MIT | downloaded during the build |
| FreeType 2.14.3 | FreeType License or GPL-2.0, at your choice; used here under GPL-2.0 | downloaded during the build |

## Shipped next to the program

| Component | License | Package |
|---|---|---|
| SDL3 | zlib | Mac (from Homebrew), Steam Deck (3.4.18, built in the container), Windows (3.4.18, official package) |
| Vulkan loader | Apache-2.0 | Mac (from Homebrew); on the Steam Deck and Windows the system provides it |
| MoltenVK | Apache-2.0 | Mac (from Homebrew) |
| Inter 4.1 (font) | SIL Open Font License 1.1 | all |
| PromptFont 1.10 (font) | SIL Open Font License 1.1 | all |

The packages carry the license texts in the folder `licenses` (Mac: `Contents/Resources/licenses`).

## Used only for tests

| Component | License | Where it comes from |
|---|---|---|
| doctest | MIT | part of dreamcomp |

The licenses of dreamcomp and of the components it contains or downloads were read in a dreamcomp checkout at the
pinned commit, including its `THIRD_PARTY_NOTICES.md`. Those of SDL3, the Vulkan loader and MoltenVK are the ones
their projects and the Homebrew packages state.
