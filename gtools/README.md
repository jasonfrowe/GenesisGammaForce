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

## Music: `generate_music.py`

MegaGammaForce's composer (`musicgen/compose.py`, `silvergun.py`, `arcade.py`, `tracks.py`,
`drum_patterns.py`: the same files, so a seed composes the same notes) arranged for the
Genesis by `musicgen/genesis.py`, with YM2612 patches from Furnace's instrument library
(`musicgen/genbank.py`, `musicgen/fui/`). `musicgen/furwriter.py` writes Furnace 0.6.8.1 modules.

```sh
python3 gtools/generate_music.py --list                                     # the 19 tracks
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
