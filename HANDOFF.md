# Handoff — 2026-12-20 (milestone 3 begun: stage 2 done)

## State
- Stages 1 and 2 play: title (stage select, boss rush), waves and ground units, the warning, the boss
  (GAMMA CORE, SPIRE WARDEN), results, the next stage, game over. The user has played stage 1 through
  by hand a few times: it's good. Stage 2 has only been played by scripts.
- Music by XGM2 (`res/resources.res`, 20 tracks); the user is mastering it. Sound effects: MGF's 18 as
  PCM (`gtools/generate_sfx.py`), on XGM2's PCM channels 2 and 3.
- Bosses 3-9 are NULL in `stage_defs`: those stages end after the warning.
- New with stage 2, and shared by the stages to come:
  - Towers (`bg_hazard`, `sky_clear`/`sky_fine` masks from `import_mgf.py`): on for stages 2, 5, 6 and 8.
  - `boss_wreck_load()`: a boss sheet only one part uses gets its wreck loaded over it when the part dies.
    Stage 2's boss art ends at tile 1463 of 1536.
  - `bullet_volley()` for rings and fans. Use it, not a loop of `bullet_fire()`.
  - Bullets and shots are arrays of structs; playfield text waits when a frame's logic ends late.
- Tests (`tests/`), all with 0 lag frames; they are independent, so run them at once, each with its own
  out dir: `scroll`, `soak` (stage 1), `boss` (GAMMA CORE), `gameover`, `stage2` (to the boss), `boss2`
  (SPIRE WARDEN), `wreck` (its core killed by the hyper sword), `crash` (a tower destroys the ship).
  - Test hooks: `test_god` (poke 1), `first_stage` (0-based; 9 = boss rush), `test_boss` (1: skip each
    stage to its boss), `sword_gauge`, `lag_at[8]`, `frame_end_max`, `prof_line[4]`, `spr_dropped`,
    `pft_missing`, `enemy_no_art`, `boss_vt_end` (0x600 at most).

## Next
1. Play-test stage 2 by hand: the towers, the enemies steering round them, the Warden's difficulty.
2. Stage 3, the battleship: the first tile boss. It needs `hull_t`, `bg_layer_show/move/hide` on plane A,
   craters, the hull's tiles in PAL3 with the boss's sprites, and the art `import_mgf.py` skips now
   (hull tiles and map, items with a palette of their own). Stages 5-9 use the same.
3. Then 4 (the train, a boss from tables), 5, 6 (palette fade), 7, 8, 9 (flares, rush, GAMMA PRIME).

## Backlog
- Lag still in stage 5's waves (9 frames) and stage 6's (3), seen with the vulcan held. Look at it with
  those stages.
- The wreck copies are purple, where MGF's were brown: PAL1 has no brown ramp.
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
- `VDP_setTileMapDataRow()` costs about 1500 cycles a call; hud.c writes the data port itself.
- First `tools/build.sh` must be serial (it is): with `make -j`, C files can compile before `res/resources.h` exists.
- Audio check without listening: `SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy mame genesis -cart out/rom.bin
  -window -video none -nothrottle -seconds_to_run 8 -wavwrite x.wav`, then look for non-silent samples.
- Every headless MAME run needs the SDL dummy drivers + `-window` (as `tools/play.sh` does), or MAME takes over the screen.
- Toolchain: SGDK v2.11 in `../SGDK`, m68k-elf-gcc 13.2.0, MAME 0.289; env in `../sgdk-env.sh`.
