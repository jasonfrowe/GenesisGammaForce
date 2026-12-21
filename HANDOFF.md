# Handoff — 2026-12-20 (milestone 3: stages 2 and 3 done)

## State
- Stages 1 to 3 play: title (stage select, boss rush), waves and ground units, the warning, the boss
  (GAMMA CORE, SPIRE WARDEN, LEVIATHAN), results, the next stage, game over. The user has played
  stages 1 and 2 by hand. Stage 3 has only been played by scripts.
- Music by XGM2 (`res/resources.res`, 20 tracks); the user is mastering it. Sound effects: MGF's 18 as
  PCM (`gtools/generate_sfx.py`), on XGM2's PCM channels 2 and 3.
- Bosses 4-9 are NULL in `stage_defs`: those stages end after the warning.
- Shared by the stages to come:
  - Towers (`bg_hazard`, `sky_clear`/`sky_fine` masks from `import_mgf.py`): on for stages 2, 5, 6 and 8.
  - Depth with a sky (`spr_over_sky`, sprites.h): ground units under it, the rest over it, and 14
    masking sprites that clip the high ones at the panels. A sprite that starts more than 31 pixels
    out from the playfield must not be added.
  - Hulls: `bg_layer_load/show/move/tile/hide` (bg.h). `import_mgf.py` writes the hulls of stages 3
    and 5-9 and merges their palettes; only stage 3's colours have been touched up (`HULL_FIX`).
  - `boss_wreck_load()`: a boss sheet only one part uses gets its wreck loaded over it when the part
    dies. `boss_frame_load()`: a 32x32 gun loads the frame it shows. Stage 2's boss art ends at tile
    1463 of 1536, stage 3's at 1468.
  - `bullet_volley()` for rings and fans. Use it, not a loop of `bullet_fire()`.
  - Bullets and shots are arrays of structs. Playfield text and map rows wait when a frame's logic ends
    late, and at most one map row is written a frame.
- Tests (`tests/`), all with 0 lag frames; they are independent, so run them at once, each with its own
  out dir: `scroll`, `soak` (stage 1), `boss` (GAMMA CORE), `gameover`, `stage2` (to the boss), `boss2`
  (SPIRE WARDEN), `wreck` (its core killed by the hyper sword), `crash` (a tower destroys the ship),
  `stage3` (to the boss), `boss3` (LEVIATHAN).
  - Test hooks: `test_god` (poke 1), `first_stage` (0-based; 9 = boss rush), `test_boss` (1: skip each
    stage to its boss), `sword_gauge`, `lag_at[8]`, `frame_end_max`, `prof_line[4]`, `spr_dropped`,
    `pft_missing`, `enemy_no_art`, `boss_vt_end` (0x600 at most).

## Next
1. Play-test stage 3 by hand: the gunboats under the clouds, LEVIATHAN's difficulty and length.
2. Stage 4, the train: its own enemy art (`ET_TRAIN`, skipped by `import_mgf.py` now) and the DUNE
   WYRM, a boss run from tables (`motion_t` chain, `pattern_t`; already in boss.c, untested).
3. Then 5 (needs `hull_t` in boss.c: the hull and craters of a boss run from tables, and `HULL_FIX`
   colours), 6 (palette fade), 7, 8, 9 (flares, rush, GAMMA PRIME).

## Backlog
- Lag still in stage 5's waves (6 frames) and stage 6's (2), seen with the vulcan held. Look at it with
  those stages.
- The wreck copies are purple, where MGF's were brown: PAL1 has no brown ramp.
- Stage 3's waves drop sprites for a few moments (149 sprite-frames, vulcan held): the masks leave 66.
- High scores aren't saved: SRAM is milestone 5.

## Notes
- Pokes in play scripts are hex. `{symbol}` works for globals the linker keeps: LTO drops ones nothing
  reads, so test-only counters are `volatile`. A peek's size must match the variable.
- `SYS_getCPULoad()` (`cpu_load`/`cpu_peak`) is the scanline the frame's logic ended on. `frame_end_max`
  counts lines from the vblank, so past 224 shows. `prof_line`: [3] the frame's start, [0] after the
  logic, [1] after the text, [2] after the sprite list.
- SGDK's DMA queue has no limit set and drops nothing: past about 7200 bytes a frame it runs on into the
  display and can cost a lag frame. The warning banner (3 KB) and the hyper sword (5 KB, every fourth
  frame; `ov_quiet()` says when it loads nothing) are the big ones.
- `lag_at` holds `frame_count`, which is about 44 behind the play script's frame. A lag frame's
  `frame_end_max` wraps, so it reads small: look at `prof_line` around it instead.
- The frame is tight: some 80 cycles more a sprite in `spr_end()` was enough for lag in stages 3, 5, 6
  and 8. Cast fire timers to `u16` before `%`: MGF's ints were 16 bits, and a 32-bit divide is slow.
- `VDP_setTileMapDataRow()` costs about 1500 cycles a call; hud.c writes the data port itself.
- First `tools/build.sh` must be serial (it is): with `make -j`, C files can compile before `res/resources.h` exists.
- Audio check without listening: `SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy mame genesis -cart out/rom.bin
  -window -video none -nothrottle -seconds_to_run 8 -wavwrite x.wav`, then look for non-silent samples.
- Every headless MAME run needs the SDL dummy drivers + `-window` (as `tools/play.sh` does), or MAME takes over the screen.
- Toolchain: SGDK v2.11 in `../SGDK`, m68k-elf-gcc 13.2.0, MAME 0.289; env in `../sgdk-env.sh`.
