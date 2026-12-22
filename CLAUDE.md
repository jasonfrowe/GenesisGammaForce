# Genesis Gamma Force — Sega Genesis / Mega Drive vertical shmup (SGDK 2.11, C)

A port of MegaGammaForce (Picocomputer 6502) with the story of AtariGammaForce (Atari 7800).

## Sources to port from
- `../../rp6502/MegaGammaForce` (C, llvm-mos): **gameplay, graphics, music, 6-button controls.**
  `src/` game code (`boss1..9.c`, `shots.c`, `player.c`, `stage.c`…), `src/gen/` stage data,
  `images/` art (`images/stageN/`), `gtools/` art generators, `music/` (OPL2: not usable here), `music/sfx`.
- `../../Atari7800/AtariGammaForce`: **story.** `storyboard/` (narrative bible, character sheets,
  `script.txt` cutscene text, `panels/` pictures), cutscene before every stage + epilogue, high scores, jukebox.
- `../MySegaGame`: an earlier SGDK game of mine (XGM2 music/PCM sfx, sprites, HUD): working SGDK examples.

## Build / run
- `tools/build.sh` → `out/rom.bin` (log `out/build.log`). Sources `../sgdk-env.sh` itself.
  Toolchain: `tools/setup_macos.sh` (SGDK v2.11 in `../SGDK`, m68k-elf-gcc **13.2** in `../toolchain`).
  Never use GCC ≥15/16: GCC 16 miscompiles SGDK (Z80 driver loads 1 byte off → no sound).
- `PROFILE=1 tools/build.sh`: a test build with extra counters (sprites per line).
- Web: every push to main builds the ROM in CI (`tools/setup_linux.sh`, cached) and publishes
  `web/index.html` (EmulatorJS, keys there) + `rom.bin` to https://jasonfrowe.github.io/GenesisGammaForce/.
  Check the run with `gh run list --workflow web.yml`.
- Headless: `tools/play.sh tests/scroll.txt [out_dir]` → `out/play/*.png` + `play.txt` (MAME `genesis`,
  6-button pad, ~10× speed). Script format (`<frame> press|release|tap|snap|peek|poke|pc|exit`) is at
  the top of `tools/emu/play.lua`; `{symbol}` becomes its address. Pokes are hex. Look at the PNGs.
- Never run MAME headless without `tools/play.sh` (or its SDL dummy-driver env + `-window`):
  it goes full screen over the user's display.
- Interactive (only when asked): `mame genesis -ctrl1 md6button -cart out/rom.bin -window`.
- SGDK docs/headers: `../SGDK/inc`, samples `../SGDK/sample` (e.g. `game/sonic`, `snd/sound-test`).

## Art
- `.venv/bin/python gtools/import_mgf.py [--preview out/preview]` (venv: `python3 -m venv .venv &&
  .venv/bin/pip install -r gtools/requirements.txt`) runs MegaGammaForce's own art generators and writes
  `src/gen/*.c/.h` (committed; never edit by hand). Palettes are designed in `gtools/genpal.py`.
- The story: `story/script.txt` and its pictures, `story/art/<name>.jpg` (the user's; `story/panels/` holds
  the 7800's, for reference), then
  `.venv/bin/python gtools/import_story.py [--preview out/preview]` → `src/gen/story.c/.h`.
- Full-colour pictures (the title and the portraits; `story/art/`): `.venv/bin/python
  gtools/import_pictures.py [--preview out/preview]` → `src/gen/pictures.c/.h`, by `gtools/genimage.py`
  (any RGB image to tiles with per-tile palettes); `src/picture.c` shows one.
- Four palettes: PAL0 FIRE (player, shots, bullets, fx, HUD), PAL1 ENEMY, PAL2 stage ground, PAL3 stage
  sky / boss. VRAM tile layout is `src/vram.h`.

## Music
- `python3 gtools/generate_music.py` (see `gtools/README.md`): MegaGammaForce's composer (same seeds →
  same notes) arranged for YM2612+PSG with Furnace-library patches → `music/fur/<Track>.fur` (the user
  masters these in Furnace) + `res/music/<Track>.vgm` (rescomp `XGM2`). Try ideas with `--scratch`.
- Never regenerate a track without `--scratch` once the user has mastered it: it overwrites the .fur and .vgm.
- `tools/build.sh` reruns `gtools/gen_meters.py` (the jukebox's meters) when a `res/music/*.vgm` has changed.
- Music must leave FM6 free (XGM2 plays PCM sfx through it). Check audio by recording (see HANDOFF.md).

## Layout
- `docs/PLAN.md` the port plan and decisions (milestones). `docs/CHANGES_FROM_MGF.md` what differs from MegaGammaForce
  (keep it in step with changes to the game that would suit it). `src/` the game: `main.c`, `bg.c` (plane rings,
  column scroll), `weather.c`, `rockets.c`, `hud.c`, `screen.c` (text screens: `cutscene.c`, `hiscore.c`, `jukebox.c`), `sprites.c` (priority groups), `input.c`, `vram.h`, `game.h`; `src/gen/` generated.
  `src/boot/` ROM header (edit `rom_head.c`). `res/` rescomp resources (music).
- `tools/` build, play, setup; `tests/` play scripts; `gtools/` generators (art import, music); `music/fur/`.

## Porting
- Port MegaGammaForce's C module by module, keeping its names, structure and comments (bullet space,
  Q4, `stage_def_t`…); change only what the hardware needs, and say why in a comment.
- The 68000 is slow per instruction: no divides or per-pixel loops in per-frame code; measure with
  `cpu_load`/`lag_frames` in a play script after any change to the frame loop.
- Test-only globals read by play scripts must be `volatile` (LTO drops unread ones).

## Conventions
- Commit style: one-line imperative subject naming the area ("Stage 1: ...", "Tools: ..."), prose body on why.
- Keep README and HANDOFF.md in step with behavior; HANDOFF.md holds state + backlog, not history.
