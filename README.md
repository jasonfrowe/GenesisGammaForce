# Genesis Gamma Force

A vertical shoot-'em-up for the Sega Genesis / Mega Drive, written in C with
[SGDK](https://github.com/Stephane-D/SGDK). It is a port of
[MegaGammaForce](https://github.com/jasonfrowe/MegaGammaForce) (Picocomputer 6502): three
weapons that combine into seven attacks on the 6-button pad, the Radiant Sword, a color chain and
nine stages with bosses. It carries the story of
[Atari Gamma Force](https://github.com/jasonfrowe/AtariGammaForce) (Atari 7800).

**Status:** just started; nothing playable yet.

## Building

macOS: `tools/setup_macos.sh` once (Homebrew; installs SGDK v2.11, builds m68k-elf-gcc 13.2.0,
MAME), then `tools/build.sh` → `out/rom.bin`. Run it in any Genesis emulator, or headless with
`tools/play.sh tests/smoke.txt`.

Use GCC 13: GCC 16 miscompiles SGDK's Z80 driver upload, and the game has no sound.

## License

GPL-3.0. See [LICENSE](LICENSE).
