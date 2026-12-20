# Handoff — 2026-12-20 (end of session: milestone 2 done, stage 1 playable with music and sound)

## State
- Stage 1 plays: title (stage select, boss rush), the stage's waves and ground units, the warning,
  GAMMA CORE, results (Victory, or the jingle if the boss escaped), the next stage, game over.
  Music by XGM2 (`res/resources.res`, 20 tracks). Sound effects: MGF's 18, rendered from its OPL2
  streams to PCM (`gtools/generate_sfx.py`), on XGM2's PCM channels 2 and 3.
- Ported from MGF, keeping its names: player, shots, bullets, enemies, stage, targets, fx, score,
  boss, boss1, util, main's states. Bosses 2-9 are NULL in `stage_defs`: those stages end after the
  warning.
- New for the Genesis: `pftext.c` (sprite text), `overlay.c` (the shared 160 tiles), `hud_gfx`
  (panel tiles for digits, icons, gems, portrait), `music.c`, `sfx.c`. The VRAM plan
  and the decisions are in docs/PLAN.md.
- `gtools/import_mgf.py` also writes the sprite sheets and layouts, enemy art per stage, waves and
  ground units, boss art and wreck copies, portraits, the logo, `gen/tables.c`, and the `resident`
  table.
- Tests (`tests/`): `scroll` (lag 0), `soak` (all of stage 1 to the results: 3 lag frames, the latest
  frame ends on line 260 of 262, CPU peak 86%), `boss` (boss rush to GAMMA CORE: 2 lag frames),
  `gameover`.
  - Test hooks: `test_god` (poke 1), `first_stage` (9 = boss rush), `lag_at[8]`, `frame_end_max`,
    `prof_line[4]`, `spr_dropped`, `pft_missing`, `enemy_no_art`.

## Next
1. Play-test stage 1 by hand (`mame genesis -ctrl1 md6button -cart out/rom.bin -window`). The sword,
   hyper sword, homing and combos haven't had eyes on them. Check the effects' level against the music:
   with the vulcan held they come out about 3-4 times the music's loudness (`GAIN` in generate_sfx.py).
   Master Victory in Furnace if wanted (`music/fur/Victory.fur`).
2. Milestone 3: stages 2-9 (docs/PLAN.md), starting with the boss VRAM overruns on stages 2 and 5.

## Backlog
- Speed: the boss fight is at the edge of the frame. Bullets are the most costly (34 lines a frame on average,
  73 at worst); then shots (18), the vblank's DMA, and `bg_commit` when a map row comes in. Ideas: an
  active-bullet list, and keeping fewer bullets on NORMAL.
- The wreck copies are navy, where MGF's were brown: PAL1 has no brown ramp.
- High scores aren't saved: SRAM is milestone 5.
- At boss time the VRAM of stages 2 and 5 is over (milestone 3). Their boss layer and boss sprites
  must share PAL3.

## Notes
- Pokes in play scripts are hex. `{symbol}` works for globals the linker keeps: LTO drops ones nothing
  reads, so test-only counters are `volatile`. A peek's size must match the variable.
- `SYS_getCPULoad()` (`cpu_load`/`cpu_peak`) is the scanline the frame's logic ended on. `frame_end_max`
  counts lines from the vblank, so past 224 shows. `prof_line`: [3] the frame's start, [0] after the
  logic, [1] after the text, [2] after the sprite list.
- SGDK's DMA queue drops what goes past 7200 bytes in a frame. The warning banner (3 KB) and the
  hyper sword (5 KB) are the big ones.
- `VDP_setTileMapDataRow()` costs about 1500 cycles a call; hud.c writes the data port itself.
- First `tools/build.sh` must be serial (it is): with `make -j`, C files can compile before `res/resources.h` exists.
- Audio check without listening: `SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy mame genesis -cart out/rom.bin
  -window -video none -nothrottle -seconds_to_run 8 -wavwrite x.wav`, then look for non-silent samples.
- Every headless MAME run needs the SDL dummy drivers + `-window` (as `tools/play.sh` does), or MAME takes over the screen.
- Toolchain: SGDK v2.11 in `../SGDK`, m68k-elf-gcc 13.2.0, MAME 0.289; env in `../sgdk-env.sh`.
