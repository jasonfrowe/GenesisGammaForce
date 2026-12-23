# What changed from MegaGammaForce

Everything the Genesis version does differently from MegaGammaForce (MGF, the Picocomputer version), for
bringing that one up to date. Compared against MGF `ae9b508` (2026-10-31), which is what was ported: nothing
has to be merged the other way. Values are MGF → here. The commit in brackets has the reasons.

"AGF" is AtariGammaForce (Atari 7800), where many of these came from.

## 1. Worth taking back: balance

None of this depends on the Genesis. Weapons and enemies belong together: take both or neither.

### Weapons [05d3f33] (`player.c`, `shots.c`, `player.h`)

| | MGF | Here |
|---|---|---|
| Top level | LV5 | **LV3** (`WP_LEVELS`) |
| Experience for each level | 50, 150, 300, 500 | 100, 300 |
| Vulcan, frames a bolt | 4, 4, 4, 3, 3 | 4; one bolt in four a frame sooner at LV2, two in four at LV3 |
| Spread, frames a volley | 10, 9, 9, 8, 8 | 10, 9, 9 |
| Spread, 7 orbs / double damage | from LV3 / from LV4 | at LV3 / never |
| Sword damage | 3, 3, 4, 4, 5 | 3, 3, 4 |
| Sword, frames a hit | 8 down to 4 (`cd()`) | 8, 6, 5 |
| Missile lock-on ring | to 96 px, 3 px a frame + 1 a level | to **80** px, **8** px a frame + 1 a level |
| Missile lock delay, frames | 12, less 2 a level | 5, less 1 a level |
| Ring's rest, frames | 16, less 2 a level | 24, less 4 a level |
| Targets a sweep | 6 | 2, 3, 4 by level |
| Missile damage / launch speed | 8 / 24 | **5 / 48** |

Homing, Homing Plasma and Wide Shot keep MGF's rule for their rate, and lose LV4 and LV5.

### Enemies [05d3f33] (`enemies.c`, `main.c`)

- Enemies of 8 HP or more (turret, drone, tank, gunboat, train, gunship) get a quarter more after 3 stages
  done and a half more after 6. It counts stages finished since the game began (`stages_done`), not the stage's
  number, because a game can begin at stage 9 with LV1 weapons. Points and experience don't change.

## 2. Worth taking back: bosses

### All of them

- **Contact** [41c5ae9]: flying into an airborne boss (stages 1, 2, 6-9) destroys the ship; MGF's can all be
  flown over. Tested against the drawn pixels here; hit boxes would do on the 6502. Attached wreckage counts;
  destroyed pods, satellites and prisms don't. LEVIATHAN and GLACIER CRAWLER are still flown over.
- **Contact with enemies**: flying into a dart, saucer, drone, wasp or gunship destroys the ship. In both versions now.
- **Reinforcements** [05d3f33]: with the core under half, up to four waves, at least 7 seconds apart: 3 red darts,
  2 blue saucers, 3 yellow darts, 2 red drones. HALO STATION's second is a gunship.
- **The spray** [05d3f33]: the big ships' cores (3, 5-9) fire a pink and a blue arm that swing within 15 degrees of
  the ship, every 8 frames, where MGF spun spirals.
- **Shut cores** [e784ce0]: a boss can name the parts that guard its core. Shut, it stops shots and takes no harm,
  nothing homes on it, and the panel says SHUT.
- **Time to escape** [c3ff062]: 4 minutes for all; MGF's have 90 seconds to 2 minutes.
- **Bullet cap** [4c3ed86]: volleys that would pass 36 (40 for MASS DRIVER) are skipped on the scripted bosses, and
  their biggest rings are thinner. Mostly for speed, but it also keeps the last phases readable.

### One by one

| Boss | Here |
|---|---|
| 1 GAMMA CORE [05d3f33] | Swoops at the ship's column every third spell of 256 frames. In the others, twice, the part nearest the ship flashes and fires six fast aimed shots |
| 2 SPIRE WARDEN [05d3f33] | Core shut until all three pods fall. Its two turrets moved from (±26, -20) with 50 HP to (±11, -30) with 100, behind the core: for the sword, and 100% |
| 3 LEVIATHAN [05d3f33] | The spray only |
| 4 DUNE WYRM [7a3c5cd] | The figure of eight reaches the bottom of the screen; it chases the ship for 4 seconds after 3, 6 and 9 parts fall; touching a live part kills. Its last spiral and ring are thinner |
| 5 GLACIER CRAWLER [4c3ed86] | A blizzard in the last phase |
| 6 HALO STATION [e784ce0] | Core shut until all four satellites fall |
| 7 MASS DRIVER [343d11b] | The muzzle glows before its first burst too: MGF's came with no warning |
| 8 HIVE MOTHERSHIP [9ea3cd5] | Eye shut until one mandible falls; it glares before its first ring too |
| 9 GAMMA PRIME [c3ff062, 0e3859a] | AGF's fight, on MGF's hull: see below |

**GAMMA PRIME:** the core starts sealed, and only the Hyper Sword breaks the two nodes that replace its top
turrets (40 HP each). The first opens the core; at half its HP it seals again and the prisms grow back; the second
opens it for good. Three prisms, not four. It dives in every third spell. The core always fires rings, so there is
pink to charge the sword. The core's and cannons' rings are pink and blue by turns, and once the emitter is gone the
core adds a pink fan at the ship, or the Hyper Sword hardly charges.

## 3. Worth taking back: stages

- **Stage 5, blizzards** [4c3ed86]: two stretches of the stage, with snow, a wind that pushes the ship left, and gusts
  that whiten the ice.
- **Stage 7, rockets** [343d11b]: the bases fire them up the screen from behind the ship. One shows its nose for 48
  frames, blinking and hissing, then rises; touching it kills, and shots stop on it.
- **Stage 9** [8fe1def]: no rush of guardians, straight to GAMMA PRIME; if it escapes, the stage is played again
  instead of ALL CLEAR. (The title's Boss Rush stays.)
- **Stage 9, flares** [c3ff062, c88a1dd]: they take turns at half MGF's pace, and scroll with the Sun's surface
  instead of over it.
- Maps, waves, scroll speed, enemies' own attacks, scoring and the chain are MGF's, unchanged.

## 4. The rest of the game, from AGF

- **Modes** [49076de]: EXPERT is MGF's fire. NORMAL (the default) has about half the bullets: single shots go half
  the time, rings and fans have half as many, at most 40 fly. TEDDY BEAR adds five ships and armour for each.
- **Story** [0a42728 and later]: a cutscene before every stage and an epilogue, with four more tunes.
- **High scores** [49076de]: five with initials for each mode and for the boss rush, saved. MGF saves one of each.
- **Jukebox** [49076de]: 24 tracks, with meters.
- **Title** [eae13d4]: a painted picture and the GENESIS GAMMA FORCE logo.

## 5. Controls and feel

- The sword is on two buttons, either side of the Hyper Sword [b8f1a50]. MGF has one for each.
- Enemy bullets are solid pink and solid light blue: MGF's share a white core and were hard to tell apart on
  stage 9 [c88a1dd].

## 6. Only for the Genesis: leave behind

- The screen is 224 lines, not 240, so the playfield is 16 shorter. Check anything here that depends on the
  bottom of the screen (the swoops of bosses 1 and 9, DUNE WYRM's path, the rockets) against 240.
- Four palettes, 80 sprites and the VRAM budget: recoloured art, flicker, art loaded a frame at a time.
- The arrays of structs, patterns that count down and turrets that turn every fourth frame are for the 68000. MGF's
  array per field suits the 6502.
- Music arranged for the YM2612 and PSG (same notes), sound effects as PCM, and their fixes [902e107, 59e3d40]. The
  instrument bug was in this version's writer for Furnace files.
- The web player, the toolchain and the test tools. `gtools/balance.py` measures weapons against stages and could
  be a model for MGF's own playtests.

## A sensible order

1. Weapons with the tougher enemies.
2. The boss rules shared by several: shut cores, the spray, reinforcements, contact.
3. Each boss's own changes; GAMMA PRIME last, as it is the biggest.
4. Blizzards and rockets.
5. The modes. Story, scores and jukebox depend on how much ROM and XRAM is left, which hasn't been checked.

Kept by hand: add a line here when a change to the game would suit MGF too.
