# Handoff — 2026-12-19

## State
- Repo created: SGDK skeleton only. `src/main.c` is a placeholder (title text + live 6-button pad readout).
- Toolchain on this Mac: SGDK v2.11 (`../SGDK`, libmd rebuilt), m68k-elf-gcc 13.2.0 (`../toolchain/m68k-gcc13`),
  Homebrew binutils/openjdk/MAME 0.289; env in `../sgdk-env.sh`. `tools/setup_macos.sh` redoes all of it.
- Verified: `../MySegaGame` builds and runs headless with music (checked by recording audio with `-wavwrite`).

## Next
1. Plan the port in `docs/DESIGN.md`: Picocomputer → Genesis video mapping (320×224, 4×16-color palettes,
   planes A/B + window for HUD, 80 sprites / 20 per line), what MegaGammaForce's `gtools` can be reused for.
2. Asset pipeline: convert `images/` to indexed PNGs rescomp accepts; stage maps → MAP/TILEMAP resources.
3. Player + Vulcan/Homing/Spread on a scrolling stage 1 with A/B/C + X/Y/Z combos (6-button).
4. Music: the generator works (`gtools/generate_music.py`); no tracks kept yet. Pick styles/seeds per track
   (MegaGammaForce's `gtools/music_manifest.json` has its seeds), keep them, master in Furnace, wire XGM2_play.
   Sfx: PCM through XGM2 (channels 2-3; FM6 is the DAC).
5. Story: cutscene engine (portrait + teletype text) fed from AtariGammaForce `storyboard/script.txt`.

## Music generator (2026-12-19)
- All 19 tracks from MegaGammaForce's manifest generated, exported and converted by xgm2tool. A test ROM
  playing Stage 1 via XGM2 matched Furnace's own render (envelope correlation 0.98, no dropouts).
- Patches: 103 Furnace-library .fui files in `gtools/musicgen/fui/`, macros kept (the drums are arp sweeps).
- Known: snares render ~half as loud as kicks; master in Furnace.

## Notes
- First `tools/build.sh` must be serial (it is): with `make -j`, C files can compile before `res/resources.h` exists.
- Audio check without listening: `SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy mame genesis -cart out/rom.bin
  -window -video none -nothrottle -seconds_to_run 8 -wavwrite x.wav`, then look for non-silent samples.
- Every headless MAME run needs the SDL dummy drivers + `-window` (as `tools/play.sh` does), or MAME takes over the screen.
