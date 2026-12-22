# Genesis Gamma Force

A vertical shoot-'em-up for the Sega Genesis / Mega Drive, written in C with
[SGDK](https://github.com/Stephane-D/SGDK). It is a port of
[MegaGammaForce](https://github.com/jasonfrowe/MegaGammaForce) (Picocomputer 6502): three
weapons that combine into seven attacks on the 6-button pad, the Radiant Sword, a color chain and
nine stages with bosses. It carries the story of
[Atari Gamma Force](https://github.com/jasonfrowe/AtariGammaForce) (Atari 7800).

**Play it in the browser:** https://jasonfrowe.github.io/GenesisGammaForce/ (built from `main` on every
push; EmulatorJS's Genesis Plus GX core).

**Status:** all nine stages play from the title to their bosses (GAMMA CORE, SPIRE WARDEN, LEVIATHAN,
DUNE WYRM, GLACIER CRAWLER, HALO STATION, MASS DRIVER, HIVE MOTHERSHIP, GAMMA PRIME) and the results, with music and
sound effects. The story is in too: a cutscene before every stage, and the epilogue.

On the title, left and right choose the stage, the boss rush or the jukebox, and up and down the mode:
EXPERT (all the enemy's fire), NORMAL (about half the bullets) or TEDDY BEAR (NORMAL's bullets, five
ships, and armor: each ship takes one hit before it is lost, and is blue while it can). Each mode keeps
its own five high scores, saved in the cartridge's battery RAM.

## Building

macOS: `tools/setup_macos.sh` once (Homebrew; installs SGDK v2.11, builds m68k-elf-gcc 13.2.0,
MAME), then `tools/build.sh` → `out/rom.bin`. Run it in any Genesis emulator, or headless with
`tools/play.sh tests/soak.txt` (screenshots and counters; see `tests/`).

The art comes from [MegaGammaForce](https://github.com/jasonfrowe/MegaGammaForce)'s own generators:
`.venv/bin/python gtools/import_mgf.py` (see `gtools/README.md`) writes `src/gen/`.

Linux: `tools/setup_linux.sh` once (apt; builds binutils and m68k-elf-gcc 13.2.0, SGDK v2.11), then
`tools/build.sh`. CI does the same (`.github/workflows/web.yml`), caching the toolchain, and publishes
`web/index.html` with the ROM to GitHub Pages.

Use GCC 13: GCC 16 miscompiles SGDK's Z80 driver upload, and the game has no sound.

## License

GPL-3.0. See [LICENSE](LICENSE).
