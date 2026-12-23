# Handoff — 2026-12-22 (milestones 1 to 5 done; balance and bosses tuned from play-testing; to be played again)

## State
- All of it is on main and pushed; the web player has the latest ROM. `docs/CHANGES_FROM_MGF.md` lists what differs from
  MegaGammaForce, with values and commits: the user means to bring that version up to date. Add to it when a
  change to the game would suit MGF too.
- All nine stages play: title (stage select, boss rush, jukebox, difficulty), waves and ground units, the warning, the boss
  (GAMMA CORE, SPIRE WARDEN, LEVIATHAN, DUNE WYRM, GLACIER CRAWLER, HALO STATION, MASS DRIVER, HIVE MOTHERSHIP, GAMMA PRIME), results, the next stage,
  game over. The user is happy with 1 to 5, and is play-testing the rest by hand now.
- Two bugs the user found that way, both fixed: cutscene tiles beside the bosses (`stage_load()` clears all of
  plane A, as the text screens fill it), and every sprite gone after a death (a frame with nothing but the
  sky's masks cut the sprite list short for good; `spr_end()` mends the link each frame). The tests had missed
  both: they skip the cutscenes, and check numbers more than pictures. Look at the pictures too.
- The story (`src/cutscene.c`; `story/` by `gtools/import_story.py`): AtariGammaForce's scene before each
  stage and the epilogue after ALL CLEAR, its colour animations and four tunes (its seeds). A button
  finishes the page, then turns it; Start skips the scene (new here). Made for the Genesis: pictures are
  up to 320x128 over 8 lines of text (two pages of the script split at a paragraph for it), all drawn
  again from `story/art/` (`HIRES` in import_story.py): act 3's is GAMMA PRIME's concept art, 320x128;
  the other nine the user's new art, 320x96, centred. PAL1-3, their tiles also over the panel font and
  resident sprites, which `restore_vram()` in main.c reloads after every scene. Colour animations
  (`ANIMATE` in import_story.py): pixels picked by boxes and a colour test get palette entries of their
  own, at the top of all three palettes (genimage's `reserve`), which cutscene.c steps through. The
  hangar's: only its lights, red, amber, green, round again (the user's). Every picture but stage 4's has
  some; they loop (the epilogue's cities light once and stay lit). `PAINT_OUT`
  removes stage 4's figure-eight from the user's picture (it read as odd). Act 3 isn't smoothed (`SMOOTH_BY`): it blurred into blocks. The portraits are the character sheet's, 80x112
  (`import_pictures.py`), sliding in with the briefing's header (rows 0-15 in per-row scroll). Scenes
  and changes of look fade through black (`PAL_initFade`); the teletype ticks (`SFX_BLIP`). None in the boss rush, nor when GAMMA PRIME is fought again. The script's one change is the
  prologue's buttons. A scene overwrites the stage's art, PAL2, PAL3 and the overlay: `stage_load()` follows it.
- Difficulty (`difficulty`, game.h's `DIFF_`; the title's up and down; it starts at NORMAL, as on the 7800):
  EXPERT is MegaGammaForce's fire, what this was until now. NORMAL thins every volley in bullets.c. TEDDY
  BEAR adds five ships and armour (the ship's art in VRAM is swapped for a blue copy, `spr_player_blue`).
- Weapons (2026-12-22, the user's: the top levels were too strong, the missiles too slow to lock): LV1 to LV3, at 100
  and 300 XP. LV3 is the old LV3 for spread, homing, plasma and wide; the Vulcan's is halfway to its old top,
  the sword's near its old LV4. Missiles lock faster, within 80 pixels (128 was too strong), 2 to 4 a sweep, 5 damage each.
  `gtools/balance.py` measures it (percent of enemies an unaimed, sweeping ship destroys; `--boss` times bosses):
  LV3 is 73-83% (missiles 75%, the sword 50%), the old LV5 was up to 96%. Every stage throws the same 7 to 13 HP a second, so the
  bigger enemies (8 HP up) toughen, by a quarter after three stages done and a half after six (`stages_done`,
  enemies.c's `spawn_hp()`; since the game began, as it can begin at stage 9 with LV1 weapons; the user's). LV3's
  vulcan falls from 68% to 58%, then 56% (`balance.py --done 3`, stages 5 and 8). Not yet played by hand.
- Bosses, from AtariGammaForce (2026-12-22, the user's; not yet played by hand): GAMMA CORE swoops at the ship's
  column every third 256 frames; in the other spells the part nearest the ship flashes, then fires six fast
  shots. SPIRE WARDEN's core is shut while a pod stands (its art now ends at tile 1531 of 1536); its two turrets sit behind the core,
  for the sword or the Hyper Sword (100%). The big ships' cores (stages 3, 5-9) fire `boss_spray()`, pink and
  blue arms within 15 degrees of the ship, where MGF's spun spirals. GAMMA PRIME's rings are pink and blue by turns
  (`PT_MIXED`; nearly all its bullets were pink), and its core adds a pink fan at the ship once the emitter is gone,
  to charge the Hyper Sword: a third to a half of it in 14 seconds then, on NORMAL (a tenth to a sixth before). Every boss with its core under half sends
  for fighters (boss.c's `escorts`): four waves at most, 7 seconds apart; HALO STATION's second is a gunship.
  With the core held there and nothing destroyed (EXPERT, 35 seconds), stages 1, 2 and 6 to 9 show no lag; 4 and 5 lost
  one frame each when last measured, before the contact test.
- Flying into a flying boss kills (the user's; not yet played by hand): stages 1, 2 and 6 to 9 are `SOLID_ART`
  (boss.h), tested against the pixels drawn, sprites and hull, wreckage still attached included; pods, satellites
  and prisms (`PART_LOOSE`) only while they stand. Stages 3 and 5 are flown over. Stage 7 counts as flying because
  its briefing says it hovers. The turrets atop SPIRE WARDEN are in the sword's reach from 34 to 41 pixels beside
  its middle, clear of it. `boss_touch` is the test scripts' view of it.
- Flying into a dart, saucer, drone, wasp or gunship kills (the user's; `enemies_touch()`, as in MegaGammaForce): a box
  of 8 x 12 pixels in the ship against the enemy's hit box; the enemy isn't hurt. Ground units are flown over. Test
  `enemy_touch`, which is also the test scripts' view of it.
- High scores (hiscore.c): five for each difficulty and five for the boss rush, with initials, in battery
  RAM (a mark and a sum guard it). Shown after a game and when the title is left alone.
- The jukebox (jukebox.c): 24 tracks. Its meters look up what each voice plays in `src/gen/meters.c`, which
  `gtools/gen_meters.py` makes from the .vgm files; `tools/build.sh` runs it when a track is newer.
- screen.c: the text screens all three and the cutscenes use. Their states come last in main.c's list
  (from `GS_CUTSCENE`): `bg_commit()` stands still in them.
- Music by XGM2 (`res/resources.res`, 24 tracks); the user is mastering it. All 24 were made again on
  2026-12-22, same notes: 11 instruments in 23 tracks (all but Boss7) had played with their operators read a
  byte off (furwriter.py now writes every instrument at the module's version). Their tone and balance are new,
  not yet heard by the user: do that before mastering. On hardware the music hung
  as stage 1's boss came (not in MAME). Guessed cause, a DMA stalling the Z80: the boss music now starts
  4 frames after the boss's art DMA, frames with over 1 KB of DMA wait for the Z80
  (`Z80_setForceDelayDMA`), and the DMAs outside the queue raise the bus protection (`tiles_dma()`). Sound effects: MGF's 18 as
  PCM (`gtools/generate_sfx.py`), on XGM2's PCM channels 2 and 3.
  An effect keeps its priority only for its notes (`sfx_hold`, from MGF's streams), not while its release rings:
  held to the sample's end, a chain silenced gunfire for nearly a second.
  A lead note hung into the next track one change in 6 on hardware: XGM2's mute writes its key offs closer together
  than the chip's scan (18.8 us), so some are lost. MAME doesn't model it (Nuked-OPN2 does, fed MAME's register writes with their
  times). music.c's `fix_mute()` lengthens the waits in the Z80's RAM; test `music_mute`. SGDK itself is not changed.
- A boss escapes after 4 minutes (`BOSS_TIME`), the user's rule: that is only there against camping for
  points. Tests shorten it by poking `boss_limit` once the boss is there.
- The title (main.c's `enter_title()`): AtariGammaForce's ship concept art, letterboxed, with a GENESIS
  GAMMA FORCE logo in MGF's lettering (`gtools/import_pictures.py`), the choices in the band below. Its
  tiles borrow the panel font's and resident sprites' VRAM: `leave_title()` reloads them.
- Colours (genpal.py): MGF's colours go to the nearest of the 8 Genesis colours around them in CIELAB
  (`q()`), not channel by channel, which turned blue-grays teal (stage 5's ice was mint). On a
  console and TV the blues with green close under them still read green (MAME shows them blue): stages
  1, 3 and 5's water and ice are made bluer (`COOL_STAGES`, `cool()`). `GROUND_FIX` picks a stage's
  ground colours by hand (stage 1's sea); `BULLET_MAPS` the bullets'
  (solid pink and light blue, no white cores, after play-testing on stage 9).
- Stage 9: the flares (bg.c, at AtariGammaForce's pace; they scroll with the ground, not 1.5 times as fast as
  MGF's did, so they stay on the surface: `all_stages()` in import_mgf.py), then GAMMA PRIME: MegaGammaForce's hull,
  AtariGammaForce's fight. No rush of guardians before it (the user's choice), and if it escapes the
  stage is played again (boss9.c's top comment has its phases). `part_shut` seals any part, `PART_HYPER` ones yield only to the Hyper Sword,
  `boss_regrow()` brings a part back. The flares are on plane A, so they stop when a boss comes (the
  7800's go on through the last fight).
- Shared by the stages to come:
  - Towers (`bg_hazard`, `sky_clear`/`sky_fine` masks from `import_mgf.py`): on for stages 2, 5, 6 and 8.
  - Depth with a sky (`spr_over_sky`, sprites.h): ground units under it, the rest over it, and 14
    masking sprites that clip the high ones at the panels. A sprite that starts more than 31 pixels
    out from the playfield must not be added.
  - Hulls: `bg_layer_load/show/move/tile/hide` (bg.h). `import_mgf.py` writes the hulls of stages 3
    and 5-9 and merges their palettes; only the colours of stages 3 and 6 to 9 have been touched up (`BOSS_FIX`). A boss run
    from tables names its craters and sockets in a `hull_t`; boss.c does the rest (stage 5's is the first).
  - `boss_wreck_load()`: a boss sheet only one part uses gets its wreck loaded over it when the part
    dies. `boss_frame_load()`: a 32x32 gun loads the frame it shows. Stage 2's boss art ends at tile
    1531 of 1536, stage 3's at 1468, stage 5's at 1527, stage 7's at 1521: some of
    their parts load the frame they show too (`PART_STREAM`; stage 7's small turrets as well).
  - Bosses run from tables (`motion_t`, `pattern_t`): stage 4's is the first. `draw_link()` leaves out
    the hidden columns of a chain's links, or the wyrm loses its tail to the 320 pixels a line.
  - Boss code was 40% of the wyrm's frame: patterns count down (no divides) and fire one volley a frame,
    `bullet_cap` limits the air, targets are one array of structs with a box around them all.
    Holding the vulcan still shows no lag where a moving spread shot does: test with `boss4_spread`.
  - Weather (weather.c, `stage_def_t.blizzard`): snow in its own sprite group, the first to give way;
    the wind, which player.c adds to the ship; `bg_pale()` whitens the ground in the gusts.
  - Rockets from behind (rockets.c, `stage_def_t.rockets`), AtariGammaForce's: in the snow's VRAM, a target
    with `TGT_NONE` and `shut` (stops shots, nothing homes on it). `sfx_hiss` is made in generate_sfx.py.
  - The ground's fade (`bg_set_fade`, `stage_gfx_t.fade_first`): blue rounds up, or 3 bits turn it green.
  - Satellites: `orbit_*` in `motion_t` (stage 6's is the first).
  - `bullet_volley()` for rings and fans. Use it, not a loop of `bullet_fire()`.
  - Bullets, shots, targets and enemies are arrays of structs. Playfield text and map rows wait when a frame's logic ends
    late, and at most one map row is written a frame.
- Tests (`tests/`), all with 0 lag frames but `boss8`, `boss8_shut` and `boss9_nodes` (2 each: see the backlog); they are independent, so run them at once, each with its own
  out dir: `scroll`, `soak` (stage 1), `boss` (GAMMA CORE), `gameover`, `stage2` (to the boss), `boss2`
  (SPIRE WARDEN), `wreck` (its core killed by the hyper sword), `crash` (a tower destroys the ship),
  `stage3` and `stage4` (to the boss), `boss3` (LEVIATHAN), `boss4` (DUNE WYRM), `boss4_spread` (moving, spread: the
  heaviest load), `stage5`, `boss5` (GLACIER CRAWLER), `stage6`, `boss6` (HALO STATION),
  `boss6_shut` (its core can't be hurt before the satellites are gone),
  `stage7`, `boss7` (MASS DRIVER), `rocket` (a rocket destroys a ship that sits still),
  `stage8`, `boss8` (HIVE MOTHERSHIP), `boss8_shut` (its eye),
  `sword` (X and Z both swing it, also over a held gun), `stage9`, `flare` (kills only as it erupts), `boss9` (GAMMA PRIME; it escapes and the stage
  begins again), `boss9_nodes` (its phases, ALL CLEAR, the epilogue,
  the high scores and the title), `prologue`, `briefing` (stage 2's, skipped with Start), `hiscore`,
  `hiscore_saved` (after it, both with the same `MAME_ARGS="-nvram_directory <dir>"`), `jukebox`, `teddy`,
  `boss1_dive`, `boss2_tops`, `escort`, `boss_touch`, `boss_touch_hull` (above), `music_mute` (the sound driver's fix is in), `enemy_touch` (five lives lost, one to each type),
  `panel_level` (the panel's level follows the weapon),
  `boss_after_scene` (look at its pictures: no cutscene tiles beside the hull),
  `empty_sky` (sprites come back after a frame without any), `bossrush` (the title's, all nine). `stage5_spread` still shows 5.
  The whole suite takes about a minute, eight at a time, longest first. The scripts assert nothing: compare their
  values with the comments at their tops.
  - Test hooks: `no_cutscenes` (poke 1 before Start, or the stage waits for the story; it
    skips the high scores too), `difficulty` (0 EXPERT, which the lag tests use: it has the most bullets), `test_god` (poke 1), `test_level` (1 to 3 holds every weapon there), `first_stage` (0-based; 9 = boss rush), `test_boss` (1: skip each
    stage to its boss), `sword_gauge`, `lag_at[8]`, `frame_end_max`, `prof_line[4]`, `spr_dropped`,
    `pft_missing`, `enemy_no_art`, `boss_vt_end` (0x600 at most).

## Next
1. The user is testing on real hardware: fix what they find first. To confirm there: the music at
   stage 1's boss (and every boss), the bluer water (stages 1, 3) and ice (5), stage 4's picture,
   the cutscenes' animations (the hangar lights looping, the others back).
   The web player (https://jasonfrowe.github.io/GenesisGammaForce/, `.github/workflows/web.yml`): not
   yet tried by hand. Whether EmulatorJS's Genesis Plus GX gives a 6-button pad (the swords on A, S and D)
   is unconfirmed; on a 3-button pad Z+X+C is the sword.
   Also only seen in MAME so far: the title picture and `restore_vram()` after it; cutscene fades
   (`PAL_initFade`, `PAL_getColors` reading CRAM, the DMA queue flushed in `finish()`), the portrait
   slide (per-row scroll), the teletype tick; the bullets; stage 9's flares.
   Not yet confirmed by hand from before:
   - the two fixes above, on every boss, and dying in stages 2, 3, 5, 6, 8 and 9;
   - stages 6 to 9: HALO STATION with its core shut, the rockets' pace (`EVERY`, `WAIT`, `RISE` in
     rockets.c), MASS DRIVER, HIVE MOTHERSHIP, the flares, GAMMA PRIME (`NODE_HP`, the dives);
   - 2026-12-22's balance and bosses (State, above). Above all: whether stages 4 and 7 are a step up or a wall in a
     full run; whether the missiles are still too strong (next, fewer locks a sweep: `lock_most`); SPIRE WARDEN's
     turrets by sword, from the narrow strip beside it; MASS DRIVER being solid though it has treads;
   - NORMAL and TEDDY BEAR (only measured), above all whether NORMAL charges the Hyper Sword twice against GAMMA
     PRIME in 4 minutes: about 30 to 40 seconds a charge once its guns are gone;
   - the music made again on 2026-12-22, before mastering it;
   - flying into enemies: is the ship's box (8 x 12) fair, above all with darts diving at it?
   - on hardware, no lead note left hanging as the music changes (skip the first cutscene a dozen times or more);
   - the story's pace (a letter a frame), its four new tunes, the high score entry and the jukebox.
2. Then milestone 6 (docs/PLAN.md): balance, a stricter emulator, PAL, a manual (the pictures are
   redrawn: the user's art).
3. The pictures: to check what an animation picks, overlay `animations()`'s reserve map on the picture.
   To change a picture: replace `story/art/<name>.jpg` (or its box and size in `HIRES`), run import_story.py with
   `--preview`, look at `story_hi_<name>.png`, build, play the scene. `HIRES_TILES` must stay within 807.

## Backlog
- The web build fails when `ftpmirror.gnu.org` picks a bad mirror (once, 2026-12-22); `gh run rerun <id> --failed`
  got past it. It only downloads when the toolchain isn't cached: after a change to `tools/setup_linux.sh`, or a week
  or so without a build.
- HIVE MOTHERSHIP (`boss8`) is at the edge of its frame: `boss8` and `boss8_shut` lose 2 (the contact test cost one of
  them), and changes that never run there move it, by code layout or the RNG's seed. Lighten its frame. GAMMA
  PRIME's `boss9_nodes` loses 2 since the contact test.
- Stage 5's last blizzard loses 4 frames with the spread shot on the move, and stage 7's waves 3 (with or
  without the rockets). HIVE
  MOTHERSHIP loses 4 with it in 90 seconds, GAMMA PRIME 2, each by a few lines.
- HALO STATION's core is shut while a satellite orbits, as AtariGammaForce's (`guard_first`, `guard_n` in
  boss_def_t; the HUD says SHUT, the bar is gray and the core doesn't pulse). Of AtariGammaForce's gunship
  pairs, one gunship comes, with the reinforcements. HIVE MOTHERSHIP's eye is shut until one mandible falls (`guard_open`); its closed
  lids are drawn by import_mgf.py (`shut_eye`).
- AtariGammaForce's stage 5 also drops slabs of ice from the shelves, and its GLACIER CRAWLER is longer,
  with a bridge and a drive to the reactor sled. Not done here: the boss is MegaGammaForce's.
- The wreck copies are purple, where MGF's were brown: PAL1 has no brown ramp. Stages 4 and 6 to 9 draw them in
  the boss's own palette instead (`WRECK_OWN` in genpal.py); others could be.
- The Gamma Core fills the 80 sprites: shots and explosions flicker in the thick of it.
- The DUNE WYRM moves as AtariGammaForce's (path to the bottom, a chase per 3 parts down) and, as there,
  kills on contact, by its parts' hit boxes (`SOLID_PARTS`), though it is on the ground. The 7800's head can't be hurt
  until the rest is down: not done here. (The user: maybe.) Not wanted: HALO STATION's debris,
  GLACIER CRAWLER's falling ice, SPIRE WARDEN's dive.
- LEVIATHAN loses about 1 frame in a minute with the spread shot (its turrets and darts together).
- Stage 3's waves drop sprites for a few moments (149 sprite-frames, vulcan held): the masks leave 66.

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
- The frame is tight: some 80 cycles more a sprite in `spr_end()` was enough for lag in stages 3, 5, 6
  and 8. Cast fire timers to `u16` before `%`: MGF's ints were 16 bits, and a 32-bit divide is slow.
- `VDP_setTileMapDataRow()` costs about 1500 cycles a call; hud.c writes the data port itself.
- First `tools/build.sh` must be serial (it is): with `make -j`, C files can compile before `res/resources.h` exists.
- Audio check without listening: `SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy mame genesis -cart out/rom.bin
  -window -video none -nothrottle -seconds_to_run 8 -wavwrite x.wav`, then look for non-silent samples.
- Every headless MAME run needs the SDL dummy drivers + `-window` (as `tools/play.sh` does), or MAME takes over the screen.
- Toolchain: SGDK v2.11 in `../SGDK`, m68k-elf-gcc 13.2.0, MAME 0.289; env in `../sgdk-env.sh`.
