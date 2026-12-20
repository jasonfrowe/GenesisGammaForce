# Handoff — 2026-12-19

## State
- SGDK skeleton, music pipeline and the 19 draft tracks. `src/main.c` is a placeholder (title text + live 6-button pad readout).
- Toolchain on this Mac: SGDK v2.11 (`../SGDK`, libmd rebuilt), m68k-elf-gcc 13.2.0 (`../toolchain/m68k-gcc13`),
  Homebrew binutils/openjdk/MAME 0.289; env in `../sgdk-env.sh`. `tools/setup_macos.sh` redoes all of it.
- Verified: `../MySegaGame` builds and runs headless with music (checked by recording audio with `-wavwrite`).

## Next
The plan is `docs/PLAN.md` (sources, hardware mapping, decisions, milestones). Milestone 1, the engine:
1. `gtools/import_mgf.py`: MegaGammaForce's PNGs → the four Genesis palettes (report lost colours).
2. Screen layout: H40, HUD on plane B side columns (high priority, column vscroll 0), ground on plane B,
   sky layer on plane A with parallax; stage 1's map streamed a row at a time.
3. Sprite list with the budget (80, 20 a line), priority groups that rotate on overflow; 6-button input
   as decided (A/B/C guns, chords for combos, X sword, Y hyper).
4. Test: stage 1 scrolls to the boss with no lag frames (a lag counter read by a play script).
Music: 19 tracks kept (MegaGammaForce's seeds), not yet mastered or wired up (`XGM2_play`). Still to make:
AtariGammaForce's 4 story tunes (seeds in its `tools/music_manifest.json`), Victory, PCM sfx.

## Music generator (2026-12-19)
- All 19 tracks from MegaGammaForce's manifest are kept in `music/fur` + `res/music` (266 KB as XGM2). A test ROM
  playing Stage 1 via XGM2 matched Furnace's own render (envelope correlation 0.98, no dropouts).
- Patches: 103 Furnace-library .fui files in `gtools/musicgen/fui/`, macros kept (the drums are arp sweeps).
- Known: snares render ~half as loud as kicks; master in Furnace.

## Notes
- First `tools/build.sh` must be serial (it is): with `make -j`, C files can compile before `res/resources.h` exists.
- Audio check without listening: `SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy mame genesis -cart out/rom.bin
  -window -video none -nothrottle -seconds_to_run 8 -wavwrite x.wav`, then look for non-silent samples.
- Every headless MAME run needs the SDL dummy drivers + `-window` (as `tools/play.sh` does), or MAME takes over the screen.
