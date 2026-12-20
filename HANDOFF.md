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
4. Music: re-export Furnace songs for Genesis (YM2612+PSG) → XGM2; sfx as PCM or PSG.
5. Story: cutscene engine (portrait + teletype text) fed from AtariGammaForce `storyboard/script.txt`.

## Notes
- First `tools/build.sh` must be serial (it is): with `make -j`, C files can compile before `res/resources.h` exists.
- Audio check without listening: `SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy mame genesis -cart out/rom.bin
  -window -video none -nothrottle -seconds_to_run 8 -wavwrite x.wav`, then look for non-silent samples.
- Every headless MAME run needs the SDL dummy drivers + `-window` (as `tools/play.sh` does), or MAME takes over the screen.
