# Genesis Gamma Force: port plan

## What comes from where

MegaGammaForce (MGF) is written in C, so its game code ports to SGDK
almost line for line. It is the base. AtariGammaForce (AGF) adds the
story and the things around the game.

| From MGF (gameplay, art) | From AGF (story, meta) |
|---|---|
| Three guns, seven attacks, 6-button controls | Cutscene before every stage, and the epilogue (`storyboard/script.txt`) |
| Radiant Sword, Hyper Sword, weapon levels LV1-5 | Thorne, Maya and Gamma Prime: portraits, briefings, act breaks |
| Colour chain, extends, score | Difficulty: EXPERT / NORMAL / TEDDY BEAR |
| Nine stages: maps, waves, ground units, obstacle masks, flares, palette fades | High score table: five per difficulty, initials, saved |
| Nine multi-part bosses (`boss1-3.c` code, the rest `boss.c` data) | Jukebox with meters and the dancing ship |
| Boss rush, RUSH HI, stage select on the title | Story tunes: Prologue, Briefing, ActBreak, Epilogue (seeds in AGF's manifest) |
| 16-colour 4bpp art (the Genesis's own tile format) | Pause |
| Music: the composer and seeds (done, `gtools/`) | |

## Decisions (2026-12-19)

- **Controls:** A Vulcan, B Homing, C Spread. Holding two guns fires
  their combo, as in MGF: A+B Homing Plasma, A+C Wide Shot, B+C Homing
  Missile. X is the Radiant Sword, Y the Hyper Sword; Z is free. On a
  3-button pad, A+B+C is the sword, and the Hyper Sword when the gauge
  is full.
- **Difficulty:** AGF's three modes. EXPERT is MGF's full patterns
  within the sprite budget, NORMAL AGF's thinned patterns, TEDDY BEAR
  NORMAL plus five ships with armour.
- **Bosses:** MGF's, except GAMMA PRIME, which uses AGF's finale: the
  core opens only after the Hyper Sword breaks the node on top.
- **Cutscene pictures:** AGF's panels converted first. Full-resolution
  Genesis pictures come in the polish milestone.

## Hardware mapping

| | MGF (RP6502 VGA) | Genesis |
|---|---|---|
| Screen | 320x240, playfield 192x240 between two 64-pixel HUD panels | H40 320x224 (NTSC). Same layout; the playfield is 16 lines shorter |
| Ground | Plane 0 fill layer | Plane B |
| Sky layer, boss hulls | Plane 1 fill layer, parallax 1.5x | Plane A, with its own scroll; hulls move it horizontally |
| HUD | Plane 2 text and sprites | Plane B's four side columns each side, **high priority**, with their own column vscroll fixed at 0 (vscroll per 16-pixel column) |
| Sprites | About 180 across three lists | 80 in all, 20 a line, up to 32x32 each |
| Palettes | 16 palettes of 16 colours | 4 palettes of 15 colours plus transparency; 9-bit colour |
| CPU | 6502, 8 MHz | 68000, 7.67 MHz (far more done per cycle) |
| Stage data | Loaded from ROM files into XRAM | In ROM; tiles DMA'd to VRAM when a stage starts |

**HUD.** The window plane can't cover both sides at once, so the HUD
goes on plane B instead.
- Plane B's tiles have priority bits. HUD tiles set high priority, and
  the game's sprites and plane A stay low priority, so the panels cover
  anything that leaves the playfield, as in MGF.
- Plane A's hscroll is then free for the boss hulls.
- Score digits, gems and the weapon icon become HUD tiles, not sprites,
  to save sprites.

**Sprites are the tight budget:** 80 a frame and 20 a line.
- A sprite list is built each frame in a fixed priority: player and
  sword, then boss parts, enemies, bullets, shots, explosions.
- If the list overflows, the order of each group rotates each frame, so
  the overflow flickers rather than vanishing.
- Shots are packed in pairs, one sprite each.
- Bullet caps: about 40 on EXPERT, about 20 on NORMAL (AGF's thinned
  patterns).
- A `lag_frames` and sprite-overflow counter, like MGF's playtests, says
  whether a stage stays within budget.

**Palettes:**
- PAL0: player, shots, pink and blue bullets, explosions, HUD.
- PAL1: enemies. Red, blue, yellow and gray ramps of three shades each,
  plus outline and highlight.
- PAL2: the stage's ground.
- PAL3: the stage's sky layer and its boss.
- A tool remaps MGF's 16 palettes into these four and reports any colour
  that's lost.
- Hit flash: switch the sprite's palette for a frame.
- MGF's palette fades (stage 6 darkening) are palette writes during
  vblank.

## Assets

| | How |
|---|---|
| Sprites and tiles | `gtools/import_mgf.py`: MGF's `images/` PNGs → palette-mapped PNGs → rescomp `SPRITE`/`TILESET` |
| Stage maps | MGF `map.bin` (16x16 metatiles, 12 columns) streamed into plane B a row at a time as it scrolls. Same for the sky layer and hulls on plane A |
| Waves, ground units, masks | MGF `script.bin` and `src/gen/*.h` tables, used as they are |
| Music | Done: 19 tracks. To add: AGF's 4 story tunes from their seeds, and Victory |
| Sound effects | XGM2 effects are PCM only. `gtools/generate_sfx.py` makes them as FM instruments in Furnace and renders them to 8-bit WAVs (rescomp `WAV`, `XGM2` driver). MGF's sfx list is the menu |
| Cutscenes | AGF's `script.txt` as it is. Pictures: AGF's 160x96 panels widened to 320x96 and recoloured first; redrawn at full Genesis resolution later. Portraits likewise |
| Save | Battery SRAM (SGDK `SRAM_*`): high scores and RUSH HI |

## Milestones

Each one ends with a ROM that runs in `tools/play.sh`, screenshots of
the new parts, and HANDOFF.md updated.

1. **Engine:** screen layout, the HUD on plane B, plane B and plane A
   scrolling with parallax, stage 1's ground and sky from MGF data, the
   sprite list and its budget, 6-button input. Test: stage 1 scrolls
   start to boss with no lag frames.
2. **Stage 1 complete:** player, seven weapons, swords, levels, waves,
   ground turrets, bullets, chain, score, extends, GAMMA CORE, results.
   Plus music and sfx, title and game over.
   - Tests: `soak` and `boss` scripts (MGF's `playtest.py` as Lua play
     scripts) report lag frames and sprite overflow.
3. **Stages 2-9:** obstacles and masks, the data boss engine and hulls
   on plane A, trains, flares, palette fades, all bosses, boss rush.
   About one stage per session.
4. **Story:** cutscene engine (teletype text, pictures, portraits),
   prologue, briefings, act breaks, epilogue, story tunes.
5. **Around the game:** difficulty modes, high-score entry and SRAM,
   jukebox, pause, title with stage select.
6. **Polish and release:**
   - balance per difficulty
   - check in a second, stricter emulator (BlastEm or Genesis Plus GX)
   - PAL timing
   - README with screenshots, and a manual like AGF's

## Risks

- **Sprites per line:** dense bullet curtains with enemies in the same
  rows.
  - The rotation makes this flicker, not lose objects.
  - If flicker is too much, the bullet caps come down.
- **Palette merging:** four palettes for MGF's sixteen may flatten some
  stages.
  - Fall back to a per-stage enemy palette, or shadow/highlight for
    effects.
- **Stage 3's battleship and wide hulls:** plane A is 64 cells wide, so
  a hull wider than the screen fits, but its parts have to be tracked in
  plane coordinates.
