# gtools: asset generators

Not part of the build: run by hand. Music: Python 3 standard library only. Art: the repo's
`.venv` (Pillow, numpy; `gtools/requirements.txt`).

## Art: `import_mgf.py`

Runs MegaGammaForce's own art generators (its `gtools/art`, found at `../../rp6502/MegaGammaForce`)
and writes `src/gen/`: Genesis 4bpp tiles as C arrays, maps, palettes and the stage table.
`genpal.py` holds the four Genesis palettes and maps MegaGammaForce's colours onto them; it prints
the colours that moved far. `--preview out/preview` writes MGF-beside-Genesis PNGs and map renders.

```sh
.venv/bin/python gtools/import_mgf.py --preview out/preview
```

## The story: `import_story.py`

`story/script.txt` (its format is at its top) and `story/panels/*.png` → `src/gen/story.c`: each
picture's tiles, map and palette (at most 15 colours), its colour animations (`ANIMS`) and the
scenes' pages, wrapped. It stops if a page has too many lines.

```sh
.venv/bin/python gtools/import_story.py --preview out/preview
```

## Sound effects: `generate_sfx.py`

MegaGammaForce's effects are OPL2 register streams (its `music/sfx/<name>.vgm`). This renders each
through Nuked OPL2 Lite (`opl2render/`, built with `cc` into `out/`), trims and fades the tail,
resamples to 13300 Hz and writes `res/sfx/<name>.wav`; `res/resources.res` lists them as rescomp
`WAV ... XGM2`. One gain (`GAIN`) for all keeps MGF's balance; `MAX_SECONDS` caps the long ones.
The game plays them on XGM2's PCM channels 2 (player) and 3 (enemies), mixed on FM6. It also writes
`src/gen/sfx_hold.h`: how long each effect keeps its priority, its stream's length without the release.

```sh
.venv/bin/python gtools/generate_sfx.py
```

## Hand-made tracks: `arrange_fur.py`

MegaGammaForce's Victory was written by hand in Furnace (OPL2), not composed, but on the
composer's channels and bank numbers. `arrange_fur.py` reads it (`musicgen/furreader.py`) and runs
it through the same arranger: `music/fur/Victory.fur`, `res/music/Victory.vgm`. As with the composed
tracks, once mastered, rerun only with `--scratch`.

```sh
python3 gtools/arrange_fur.py Victory
```

## Music: `generate_music.py`

MegaGammaForce's composer (`musicgen/compose.py`, `silvergun.py`, `arcade.py`, `tracks.py`,
`drum_patterns.py`: the same files, so a seed composes the same notes) arranged for the
Genesis by `musicgen/genesis.py`, with YM2612 patches from Furnace's instrument library
(`musicgen/genbank.py`, `musicgen/fui/`). `musicgen/furwriter.py` writes Furnace 0.6.8.1 modules.

```sh
python3 gtools/generate_music.py --list                                     # the 23 tracks
python3 gtools/generate_music.py --track stage1 --style 11 --scratch --export-vgm   # try an idea
python3 gtools/generate_music.py --track stage1 --seed 1998 --style 9 --export-vgm  # keep one
python3 gtools/generate_music.py --track all --from-manifest --export-vgm         # rebuild all
```

- Kept takes: `music/fur/<Track>.fur` (edit in Furnace), `res/music/<Track>.vgm` (what the ROM
  plays, via rescomp `XGM2`), recorded in `gtools/music_manifest.json` with their exact command.
  `--scratch` writes both to `music/scratch/` (gitignored) and records nothing.
- Styles: 0-8 RPDemo's (kraftwerk is the default), 9 silvergun, 10 fmrock, 11 eurobeat,
  12 chiparcade, 13 fusion. `--prog A,B`, `--bpm`, `--list-progs` as in MegaGammaForce.
- `--vol`/`--patch`: 7 values, lead,arp,bass,pad,kick,snare,hat. Volumes are offsets on the
  composer's 0-63 scale (FM columns are ×2, PSG ÷4). Patches are hex bank indices: 00-7F GM
  programs, 80-A8 their second choices, A9-FF drums. Furnace's instrument list names each
  instrument "<index> <file>", so read the values off it.
- Each export is converted with SGDK's xgm2tool as a check ("XGM2 OK"). Furnace's headless mode
  now and then aborts by itself; the tool retries, and only moves a finished VGM into place.

### Channels

| FM1 | FM2 | FM3 | FM4 | FM5 | FM6 | PSG 1-3 | noise |
|---|---|---|---|---|---|---|---|
| lead | arp | bass | pad | kick, snare, toms | free: XGM2 plays PCM sfx here | free, for your parts | hats, cymbals |

The composer's seven roles are MegaGammaForce's OPL2 channels. Kick, snare and the pitched part
of the hat role (toms, percussion) share FM5: a row with two hits keeps snare, then tom, then
kick. Drums play at C-3 plus a per-drum transpose (`genbank.DRUM_TRANSPOSE`).

### Mastering in Furnace

Open `music/fur/<Track>.fur`, adjust, then File > Export > VGM over `res/music/<Track>.vgm` (or
`furnace -subsong 0 -loops 1 -vgmout res/music/<Track>.vgm music/fur/<Track>.fur`). Keep FM6 free
of notes if the game plays PCM sound effects. Rerunning the generator without `--scratch`
overwrites both files: once a track is mastered, regenerate only into `--scratch`.

Patches are normalized so each one's loudest carrier sits at TL 4, a common starting level;
snares still come out about half as loud as kicks.

## Weighing the weapons: `balance.py`

Flies a ship that sweeps left and right with one weapon held through the stages, in headless MAME, and
prints how much of what comes each weapon destroys at each level. `--boss` times the bosses instead.

```sh
python3 gtools/balance.py --levels 1,2,3 --stages 1,3,8      # about a minute
```

## The jukebox's meters: `gen_meters.py`

Reads each `res/music/*.vgm` for when its voices are struck and writes `src/gen/meters.c`.
`tools/build.sh` runs it when a track is newer than that file.
