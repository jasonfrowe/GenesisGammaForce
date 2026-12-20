# Handoff — 2026-12-19 (end of session: milestone 1 pushed, `9686ddf`)

## State
- Milestone 1 (engine) done; `src/main.c` is a test flight over a stage, not yet the game.
  - `gtools/import_mgf.py` runs MegaGammaForce's art generators and writes `src/gen/` (committed):
    shared sprites (only the ship and flames so far), PAL0/PAL1, the HUD font bits, all 9 stages'
    ground + sky tiles, maps and palettes, the `stage_gfx` table. Previews: `--preview out/preview`.
  - Palettes: `gtools/genpal.py`, PAL0 FIRE and PAL1 ENEMY designed in Genesis levels; MGF entries map
    to the nearest allowed colour (enemy chain colours each a 3-shade ramp in PAL1, so each chain
    colour is its own copy of the art). PAL2 ground, PAL3 sky (boss later).
  - `bg.c`: plane B ground and plane A sky as 16-row rings, a map row streamed as it nears the top;
    VSCROLL_COLUMN, HUD columns fixed. Verified pixel-exact against MGF's map renders on all 9 stages.
  - `hud.c`: panels on plane B at high priority; 6 font colour sets expanded from SGDK's font.
  - `sprites.c`: groups in priority order, rotating within a group (overflow flickers); `spr_add` inline.
- Tests: `tests/scroll.txt` (stage 1 to its loop: lag 0, CPU peak 7%), `tests/sprites.txt` (88 and 134
  dummy sprites: list capped at 80, lines past 20 flicker, lag 0, load ~40%).
- Toolchain on this Mac: SGDK v2.11 (`../SGDK`, libmd rebuilt), m68k-elf-gcc 13.2.0 (`../toolchain/m68k-gcc13`),
  Homebrew binutils/openjdk/MAME 0.289; env in `../sgdk-env.sh`. `tools/setup_macos.sh` redoes all of it.

## Next: milestone 2, stage 1 complete (docs/PLAN.md)
1. Import the rest of the shared art: shots, sword, beam, missiles, enemies (4 colour copies), bullets,
   explosions, HUD icons/digits/gems, banners. Watch VRAM: font 414 + ground 256 + sky 320 tiles so far
   from TILE_USER_INDEX; stream sprite frames by DMA if it gets tight.
2. Port MGF's game code (C, ~5,500 lines): player.c, shots.c, bullets.c, enemies.c, stage.c (waves from
   `script.bin` / `stages.py`), targets.c, fx.c, score.c, boss.c + boss1.c, main.c's states. 8.8 bullet
   space and Q4 as in MGF; PF_H is 224 here (check waves and Y limits).
3. Playfield text (title, results, PAUSE, stage messages): plane A where no sky shows, or sprite text.
4. Music (XGM2_play, the Victory track, Gameover once), PCM sfx (`gtools/generate_sfx.py`, rendered in Furnace).
5. Tests like MGF's playtest: `soak` and `boss` play scripts reporting lag and dropped sprites.
Still to make for music: AtariGammaForce's 4 story tunes (seeds in its `tools/music_manifest.json`).

## Music generator (2026-12-19)
- All 19 tracks from MegaGammaForce's manifest are kept in `music/fur` + `res/music` (266 KB as XGM2). A test ROM
  playing Stage 1 via XGM2 matched Furnace's own render (envelope correlation 0.98, no dropouts).
- Patches: 103 Furnace-library .fui files in `gtools/musicgen/fui/`, macros kept (the drums are arp sweeps).
- Known: snares render ~half as loud as kicks; master in Furnace.

## Notes
- Pokes in play scripts are hex. `{symbol}` works for globals the linker keeps: LTO drops ones nothing
  reads, so test-only counters are `volatile`. Per-line sprite counts need `PROFILE=1 tools/build.sh`.
- `SYS_getCPULoad()` (exported as `cpu_load`/`cpu_peak`) is the scanline the frame's logic ended on.
- First `tools/build.sh` must be serial (it is): with `make -j`, C files can compile before `res/resources.h` exists.
- Audio check without listening: `SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy mame genesis -cart out/rom.bin
  -window -video none -nothrottle -seconds_to_run 8 -wavwrite x.wav`, then look for non-silent samples.
- Every headless MAME run needs the SDL dummy drivers + `-window` (as `tools/play.sh` does), or MAME takes over the screen.
