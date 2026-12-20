#ifndef BG_H
#define BG_H
#include <genesis.h>

/*
 * The scrolling layers. MegaGammaForce's whole ground map sat in XRAM and
 * the 6502 moved one register; here plane B is a 64x32 ring of cells and
 * each 16-pixel map row is written into it just before it scrolls into
 * view. The planes scroll per 16-pixel column (VSCROLL_COLUMN): the
 * playfield's twelve columns move, the HUD's four either side stay put.
 * Plane A holds the sky layer (clouds, towers) the same way.
 */
typedef struct
{
    const u16 *pal_ground;
    const u32 *ground_tiles;
    u16 ground_tiles_n; /* cells */
    const u8 *ground_map; /* 12 tile ids a row, top row first */
    u16 map_rows;
    u16 loop_rows; /* the map's top 2 x loop_rows rows are two copies */
    /* The parallax sky on plane A, or sky_rows 0 for none. It scrolls
     * sky_speed / 4 times as fast as the ground, and stops at its top row. */
    const u16 *pal_sky;
    const u32 *sky_tiles;
    u16 sky_tiles_n;
    const u8 *sky_map;
    u16 sky_rows;
    u8 sky_speed;
} stage_gfx_t;

#include "gen/stages.h" /* STAGE_COUNT */
extern const stage_gfx_t stage_gfx[STAGE_COUNT];

void bg_init(void);
/* Load a stage's ground and sky and start at the bottom of their maps. */
void bg_load(const stage_gfx_t *g);
void bg_reset(void);
/* Advance the scroll; returns pixels scrolled this frame (0-3). */
u8 bg_update(void);
/* Queue this frame's map rows and scroll values for the vblank. */
void bg_commit(void);
void bg_set_speed(u8 speed_q8); /* pixels per frame in 1/256 */

/* Pixels scrolled since the stage began. Drives the stage script. */
extern u16 bg_distance;
/* True once the scroll has reached the looping stretch at the top of the map. */
extern bool bg_looping;
/* Sky map pixel row at the top of the screen (0 once it has stopped). */
extern s16 bg_sky_top;

#endif
