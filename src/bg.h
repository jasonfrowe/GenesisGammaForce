#ifndef BG_H
#define BG_H
#include <genesis.h>
#include "art.h"

/*
 * The scrolling layers. MegaGammaForce's whole ground map sat in XRAM and
 * the 6502 moved one register; here plane B is a 64x32 ring of cells and
 * each 16-pixel map row is written into it just before it scrolls into
 * view. The planes scroll per 16-pixel column (VSCROLL_COLUMN): the
 * playfield's twelve columns move, the HUD's four either side stay put.
 * Plane A holds the sky layer (clouds, towers) the same way, or a tile
 * boss's hull.
 *
 * A stage's art, as gtools/import_mgf.py writes it (src/gen/stage<N>.c).
 * Its tiles are stored as unique 8x8 cells; *_cells gives each 16x16 tile's
 * four (TL, BL, TR, BR).
 */
typedef struct
{
    const u16 *pal_ground;
    const u32 *ground_tiles;
    u16 ground_tiles_n; /* cells */
    const u16 *ground_cells;
    const u8 *ground_map; /* 12 tile ids a row, top row first */
    u16 map_rows;
    u16 loop_rows; /* the map's top 2 x loop_rows rows are two copies */
    /* Ground palette entries fade_first.. (fade_n of them, 0 for none) dim
     * toward black as the stage goes on (bg_set_fade). */
    u8 fade_first, fade_n;
    /* The parallax sky on plane A, or sky_rows 0 for none. It scrolls
     * sky_speed / 4 times as fast as the ground, and stops at its top row. */
    const u16 *pal_sky;
    const u32 *sky_tiles;
    u16 sky_tiles_n;
    const u16 *sky_cells;
    const u8 *sky_map;
    u16 sky_rows;
    u8 sky_speed;
    /* Flares: sky tiles from flare_a on (group B from flare_b), which take
     * turns to erupt. 0 for none. */
    u8 flare_a, flare_b;
    /* Solid towers, or NULL for nothing solid: a mask per sky row, bit c set
     * where column c (16 pixels) is clear; and finer, for the ship, 16 bits
     * per sky tile, a 4 x 4 grid of 4-pixel cells set where it is filled in. */
    const u16 *sky_clear;
    const u16 *sky_fine;
    /* The script (stage.c). */
    const wave_t *waves;
    u8 waves_n;
    const ground_t *ground;
    u8 ground_n;
    /* The enemy art it loads (indices in enemy_art). */
    const u8 *enemy_sets;
    u8 enemy_sets_n;
    /* The boss: PAL3 while it fights, its sprites (and wrecked copies), its
     * HUD portrait; and the title's logo (stage 1). */
    const u16 *pal_boss;
    /* A boss drawn as a tile map on plane A (its hull), or hull_w 0. Its
     * colours are in pal_boss; hull_cycle says which of them move. */
    const u32 *hull_tiles;
    u16 hull_tiles_n;
    const u16 *hull_cells;
    const u8 *hull_map; /* hull_w x hull_h tile ids */
    u8 hull_w, hull_h, hull_cycle;
    const sheet_t *const *boss_art;
    u8 boss_art_n;
    bool wreck_own; /* its wrecks are in PAL3 like it, not PAL1 */
    const sheet_t *portrait;
    const sheet_t *logo;
} stage_gfx_t;

/* stage_gfx_t.hull_cycle, as gtools/genpal.py's merge_hull() sets it. */
#define HULL_ROTATE 1 /* entries 2-4 rotate */
#define HULL_LAMP_R 2 /* entry 13 blinks */
#define HULL_LAMP_G 4 /* entry 14 */

#include "gen/stages.h" /* STAGE_COUNT */
extern const stage_gfx_t stage_gfx[STAGE_COUNT];

void bg_init(void);
/* Load a stage's ground and sky into VRAM and start at the bottom of their
 * maps. The ground goes at VT_STAGE, then gap tiles are left (for the
 * enemies' art), then the sky. Returns the gap's first tile. */
u16 bg_load(const stage_gfx_t *g, u16 gap);
void bg_reset(void);
/* Advance the scroll; returns pixels scrolled this frame (0-3). */
u8 bg_update(void);
/* Queue this frame's map rows, scroll values and palettes for the vblank. */
void bg_commit(void);
void bg_set_speed(u8 speed_q8); /* pixels per frame in 1/256 */
/* The colours that fade do so as the scroll goes from from to to pixels. */
void bg_set_fade(u16 from, u16 to);
/* The ground's colours this far toward white, 0 (as they are) to BG_PALE: a
 * blizzard's gusts (weather.c). */
#define BG_PALE 3
void bg_pale(u8 level);
/* Jump to the end of the stage: the ground in its loop, the sky at its
 * empty top. For the boss rush. */
void bg_skip_to_end(void);
/* The first tile of the sky: a boss's art loads from there over it, since
 * the sky has scrolled away by then (and nothing comes after it). */
extern u16 bg_sky_vt;
/* Empty both planes, panels too, with no scroll, for a screen that isn't the
 * game's (cutscene.c): no bg_commit() until bg_load(). */
void bg_screen_clear(void);
/* Empty plane A and stop the sky, before other art replaces its tiles. */
void bg_sky_end(void);

/*
 * Towers. On a stage whose sky has solid tiles (bg_hazard), the ship
 * crashes into them, most shots and every enemy bullet stop at them, and
 * flying enemies steer around them. Missiles, plasma, the swords and the
 * hyper beam pass through.
 */
extern bool bg_hazard;
/* Is this game pixel inside a tower's art, not just its tile? What the
 * ship crashes on, tested at its middle, so it can graze one as it can a
 * bullet. */
bool bg_sky_hit_fine(s16 gx, s16 gy);
/* Is there a solid sky tile at this bullet-space pixel? Every shot asks each
 * frame and every bullet every other, so it is worked out here, in line. */
extern const u16 *bg_clear_rows; /* the sky row at bg_sky_top */
extern u8 bg_sky_fine;           /* bg_sky_top's pixels into it */
extern const u16 bg_col_bit[16]; /* 1 << column: the 68000 shifts a bit at a time */
static inline bool bg_sky_hit_bs(u8 bx, u8 by)
{
    u8 gx = (u8)(bx - 32), gy = (u8)(by - 8); /* BS_X, BS_Y */
    if (!bg_hazard || gx >= 192 || gy >= 224) /* PF_W, PF_H */
        return FALSE;
    return !(bg_clear_rows[(u16)(bg_sky_fine + gy) >> 4] & bg_col_bit[gx >> 4]);
}
/* The sky row at this game pixel row: bit c set where column c (16 pixels
 * wide) is clear of towers. All clear off the screen or with none. */
u16 bg_sky_clear(s16 gy);
/* Is a flare erupting at this game pixel? (flare_a) */
bool bg_flare_hit(s16 gx, s16 gy);

/*
 * A boss's hull takes plane A over from the sky. A hull can be taller than
 * the plane (stage 3's is 416 pixels, the plane 256), so its map rows are
 * written as they come into view, from either end.
 */
/* Queue g's hull tiles at vt and take a fresh copy of its map, no craters
 * yet. Returns the first tile after them. */
u16 bg_layer_load(const stage_gfx_t *g, u16 vt);
void bg_layer_show(void);
/* Its top left, in game pixels. */
void bg_layer_move(s16 gx, s16 gy);
/* Change a tile of the map: a crater, a hatch. */
void bg_layer_tile(u8 col, u8 row, u8 t);
/* The tile there now: 0 where the hull has a hole. */
u8 bg_layer_at(u8 col, u8 row);
/* Is the hull drawn at this game pixel? */
bool bg_layer_pixel(s16 gx, s16 gy);
void bg_layer_hide(void);

/* Pixels scrolled since the stage began. Drives the stage script. */
extern u16 bg_distance;
/* True once the scroll has reached the looping stretch at the top of the map. */
extern bool bg_looping;
/* Sky map pixel row at the top of the screen (0 once it has stopped). */
extern s16 bg_sky_top;

#endif
