# Genesis Gamma Force — Sega Genesis / Mega Drive vertical shmup (SGDK 2.11, C)

A port of MegaGammaForce (Picocomputer 6502) with the story of AtariGammaForce (Atari 7800).

## Sources to port from
- `../../rp6502/MegaGammaForce` (C, llvm-mos): **gameplay, graphics, music, 6-button controls.**
  `src/` game code (`boss1..9.c`, `shots.c`, `player.c`, `stage.c`…), `src/gen/` stage data,
  `images/` art (`images/stageN/`), `gtools/` art/music generators, `music/*.vgm` (OPL: must be
  re-made for YM2612+PSG from Furnace sources in `music/fur_levels`), `music/sfx`.
- `../../Atari7800/AtariGammaForce`: **story.** `storyboard/` (narrative bible, character sheets,
  `script.txt` cutscene text, `panels/` pictures), cutscene before every stage + epilogue, high scores, jukebox.
- `../MySegaGame`: an earlier SGDK game of mine (XGM2 music/PCM sfx, sprites, HUD): working SGDK examples.

## Build / run
- `tools/build.sh` → `out/rom.bin` (log `out/build.log`). Sources `../sgdk-env.sh` itself.
  Toolchain: `tools/setup_macos.sh` (SGDK v2.11 in `../SGDK`, m68k-elf-gcc **13.2** in `../toolchain`).
  Never use GCC ≥15/16: GCC 16 miscompiles SGDK (Z80 driver loads 1 byte off → no sound).
- Headless: `tools/play.sh tests/smoke.txt [out_dir]` → `out/play/*.png` + `play.txt` (MAME `genesis`,
  6-button pad, ~10× speed). Script format (`<frame> press|release|tap|snap|peek|poke|pc|exit`) is at
  the top of `tools/emu/play.lua`. RAM is `$FF0000`–`$FFFFFF`. Look at the PNGs to check a change.
- Never run MAME headless without `tools/play.sh` (or its SDL dummy-driver env + `-window`):
  it goes full screen over the user's display.
- Interactive (only when asked): `mame genesis -ctrl1 md6button -cart out/rom.bin -window`.
- SGDK docs/headers: `../SGDK/inc`, samples `../SGDK/sample` (e.g. `game/sonic`, `snd/sound-test`).

## Layout
- `src/` C, `inc/` headers, `res/*.res` rescomp resources (PNG/VGM/WAV), `src/boot/` ROM header (edit `rom_head.c`).
- `tools/` build, play, setup; `tests/` play scripts.

## Conventions
- Commit style: one-line imperative subject naming the area ("Stage 1: ...", "Tools: ..."), prose body on why.
- Keep README and HANDOFF.md in step with behavior; HANDOFF.md holds state + backlog, not history.
