#include "bg.h"
#include "game.h"
#include "vram.h"

#define TILE 16
#define MAP_COLS 12
#define PF_COL (PF_X / 8)     /* first plane cell column of the playfield */
#define PF_COL16 (PF_X / 16)  /* first 16-pixel scroll column of the playfield */
#define SCROLL_COLS (SCREEN_W / 16)
#define MGF_PF_H 240          /* the playfield's height in MGF */
#define RING_ROWS 16          /* map rows plane B holds (32 cells) */

u16 bg_distance;
bool bg_looping;
bool bg_hazard;
u16 bg_sky_vt;
static u16 ground_vt;

static const stage_gfx_t *gfx;
static s16 view_top;   /* ground map pixel row at the top of the screen */
static u16 map_h_px, loop_h_px;
static u8 frac;
static u8 speed = 128;
static s16 top_row;    /* the topmost map row written into the ring */

static bool sky_on;
s16 bg_sky_top;        /* sky map pixel row at the top of the screen */
static u16 sky_frac;
static s16 sky_row;    /* the topmost sky row written into plane A's ring */

static s16 vscroll_b[SCROLL_COLS], vscroll_a[SCROLL_COLS];

/*
 * Palette cycling, as MGF's bg.c: by convention entries 2-4 of the ground
 * and sky palettes rotate (water shimmers, lights run) and 13-14 blink
 * (lamps), a step every 16 frames.
 */
#define CYCLED 2 /* PAL2 ground, PAL3 sky */
static u16 shade[CYCLED][3]; /* entries 2-4 */
static u16 lamp[CYCLED][2];  /* entries 13-14 */
static u8 cycle_timer, cycle_phase;
static bool pal_dirty;
/* MGF's dim lamps, (80, 10, 20) and (30, 90, 70), in Genesis levels. */
#define LAMP_RED_DIM RGB3_3_3_TO_VDPCOLOR(2, 0, 1)
#define LAMP_GREEN_DIM RGB3_3_3_TO_VDPCOLOR(1, 2, 2)

static void capture(void)
{
    for (u8 p = 0; p < CYCLED; p++) {
        const u16 *pal = p ? gfx->pal_sky : gfx->pal_ground;
        if (!pal) {
            memset(shade[p], 0, sizeof(shade[p]));
            memset(lamp[p], 0, sizeof(lamp[p]));
            continue;
        }
        memcpy(shade[p], pal + 2, sizeof(shade[p]));
        lamp[p][0] = pal[13];
        lamp[p][1] = pal[14];
    }
}

void bg_init(void)
{
    VDP_setScrollingMode(HSCROLL_PLANE, VSCROLL_COLUMN);
    memset(vscroll_b, 0, sizeof(vscroll_b));
    memset(vscroll_a, 0, sizeof(vscroll_a));
    VDP_setVerticalScrollTile(BG_B, 0, vscroll_b, SCROLL_COLS, CPU);
    VDP_setVerticalScrollTile(BG_A, 0, vscroll_a, SCROLL_COLS, CPU);
}

/* Write map row r into its two cell rows of a plane's ring. */
static void put_map_row(VDPPlane plane, const u8 *map, const u16 *cells, s16 r, u16 base, u16 pal,
                        TransferMethod tm)
{
    u16 top[MAP_COLS * 2], bot[MAP_COLS * 2];
    const u8 *ids = &map[r * MAP_COLS];
    u16 attr = TILE_ATTR_FULL(pal, FALSE, FALSE, FALSE, base);
    for (u8 c = 0; c < MAP_COLS; c++) {
        const u16 *k = &cells[ids[c] * 4];
        top[c * 2] = attr + k[0];     /* TL */
        bot[c * 2] = attr + k[1];     /* BL */
        top[c * 2 + 1] = attr + k[2]; /* TR */
        bot[c * 2 + 1] = attr + k[3]; /* BR */
    }
    u16 row = (u16)((r % RING_ROWS) * 2);
    VDP_setTileMapDataRow(plane, top, row, PF_COL, MAP_COLS * 2, tm);
    VDP_setTileMapDataRow(plane, bot, (u16)(row + 1), PF_COL, MAP_COLS * 2, tm);
}

static void put_row(s16 r, TransferMethod tm)
{
    put_map_row(BG_B, gfx->ground_map, gfx->ground_cells, r, ground_vt, PAL_GROUND, tm);
}

static void put_sky_row(s16 r, TransferMethod tm)
{
    put_map_row(BG_A, gfx->sky_map, gfx->sky_cells, r, bg_sky_vt, PAL_SKY, tm);
}

u16 bg_load(const stage_gfx_t *g, u16 gap)
{
    gfx = g;
    PAL_setPalette(PAL_GROUND, g->pal_ground, CPU);
    VDP_setBackgroundColor(PAL_GROUND * 16); /* entry 0, the stage's backdrop */
    ground_vt = VT_STAGE;
    VDP_loadTileData(g->ground_tiles, ground_vt, g->ground_tiles_n, DMA);
    bg_sky_vt = (u16)(ground_vt + g->ground_tiles_n + gap);
    if (g->sky_rows) {
        PAL_setPalette(PAL_SKY, g->pal_sky, CPU);
        VDP_loadTileData(g->sky_tiles, bg_sky_vt, g->sky_tiles_n, DMA);
    }
    capture();
    map_h_px = g->map_rows * TILE;
    loop_h_px = g->loop_rows * TILE;
    bg_reset();
    return (u16)(ground_vt + g->ground_tiles_n);
}

void bg_skip_to_end(void)
{
    bg_distance = (u16)(map_h_px - PF_H - loop_h_px);
    /* One copy of the loop from the map's top: the ring holds the same rows. */
    view_top = (s16)loop_h_px;
    top_row = (s16)(view_top / TILE);
    for (s16 r = top_row; r <= top_row + (PF_H + TILE - 1) / TILE && r < (s16)gfx->map_rows; r++)
        put_row(r, CPU);
    if (top_row > 0)
        put_row(--top_row, CPU);
    bg_looping = TRUE;
    bg_sky_end();
    bg_commit();
}

void bg_sky_end(void)
{
    bg_hazard = FALSE;
    bg_sky_top = 0;
    if (!sky_on)
        return;
    sky_on = FALSE;
    VDP_clearTileMapRect(BG_A, PF_COL, 0, MAP_COLS * 2, RING_ROWS * 2);
}

/* The clear mask of the sky row at game pixel row gy, which is on screen. */
static u16 clear_row(u8 gy)
{
    return gfx->sky_clear[(u16)(bg_sky_top + gy) >> 4];
}

bool bg_sky_hit_fine(s16 gx, s16 gy)
{
    if (!bg_hazard || gx < 0 || gx >= PF_W || gy < 0 || gy >= PF_H)
        return FALSE;
    u16 y = (u16)(bg_sky_top + gy);
    u8 tile = gfx->sky_map[(y >> 4) * MAP_COLS + ((u16)gx >> 4)];
    return (gfx->sky_fine[tile] >> (((y >> 2) & 3) * 4 + (((u16)gx >> 2) & 3))) & 1;
}

u16 bg_sky_clear(s16 gy)
{
    if (!bg_hazard || gy < 0 || gy >= PF_H)
        return 0xFFFF;
    return clear_row((u8)gy);
}

bool bg_sky_hit_bs(u8 bx, u8 by)
{
    u8 gx = (u8)(bx - BS_X), gy = (u8)(by - BS_Y);
    if (!bg_hazard || gx >= PF_W || gy >= PF_H)
        return FALSE;
    return !((clear_row(gy) >> (gx >> 4)) & 1);
}

/* Flares: stage 9's, still to come. */
bool bg_flare_hit(s16 gx, s16 gy)
{
    (void)gx;
    (void)gy;
    return FALSE;
}

void bg_reset(void)
{
    view_top = (s16)(map_h_px - PF_H);
    frac = 0;
    bg_distance = 0;
    bg_looping = FALSE;
    speed = 128;
    /* Fill the ring with the rows on screen and the one above. */
    top_row = (s16)(view_top / TILE);
    for (s16 r = top_row; r <= top_row + (PF_H + TILE - 1) / TILE && r < (s16)gfx->map_rows; r++)
        put_row(r, CPU);
    if (top_row > 0)
        put_row(--top_row, CPU);

    /* The sky starts at the bottom of its map, or plane A is empty. It
     * starts where MGF's 240 lines had it at the top of the screen, not the
     * bottom: the waves were planned to fly clear of its towers from there
     * (MGF's airpath.py). */
    sky_on = gfx->sky_rows != 0;
    bg_hazard = sky_on && gfx->sky_clear;
    VDP_clearTileMapRect(BG_A, PF_COL, 0, MAP_COLS * 2, RING_ROWS * 2);
    if (sky_on) {
        bg_sky_top = (s16)(gfx->sky_rows * TILE - MGF_PF_H);
        sky_frac = 0;
        sky_row = (s16)(bg_sky_top / TILE);
        for (s16 r = sky_row; r <= sky_row + (PF_H + TILE - 1) / TILE && r < (s16)gfx->sky_rows; r++)
            put_sky_row(r, CPU);
        if (sky_row > 0)
            put_sky_row(--sky_row, CPU);
    } else {
        bg_sky_top = 0;
    }
    bg_commit();
}

void bg_set_speed(u8 speed_q8)
{
    speed = speed_q8;
}

u8 bg_update(void)
{
    u16 f = (u16)frac + speed;
    u8 px = (u8)(f >> 8);
    frac = (u8)f;
    view_top -= px;
    bg_distance += px;
    if (view_top <= 0) {
        /* Jump back one copy of the looping stretch: the ring already holds
         * the same rows in the same places (loop_rows is a multiple of 16). */
        view_top += (s16)loop_h_px;
        top_row += (s16)gfx->loop_rows;
        bg_looping = TRUE;
    }

    /* The sky is nearer, so it scrolls faster, until its last row. */
    if (sky_on && bg_sky_top > 0) {
        sky_frac += (u16)speed * gfx->sky_speed / 4;
        bg_sky_top -= (s16)(sky_frac >> 8);
        sky_frac &= 0xFF;
        if (bg_sky_top < 0)
            bg_sky_top = 0;
    }
    if (bg_sky_top <= 0)
        bg_hazard = FALSE; /* the sky's last screen is empty */

    /* Palette cycling: water shimmers, lights run, lamps blink. */
    if (++cycle_timer >= 16) {
        cycle_timer = 0;
        cycle_phase = (u8)((cycle_phase + 1) & 3);
        pal_dirty = TRUE;
    }
    return px;
}

void bg_commit(void)
{
    /* Keep one row written above the top of the screen. */
    s16 want = (s16)(view_top / TILE - 1);
    if (want < 0)
        want = 0;
    while (top_row > want)
        put_row(--top_row, DMA_QUEUE_COPY);

    s16 v = (s16)(view_top & 0xFF);
    for (u8 c = PF_COL16; c < PF_COL16 + MAP_COLS; c++)
        vscroll_b[c] = v;
    VDP_setVerticalScrollTile(BG_B, 0, vscroll_b, SCROLL_COLS, DMA_QUEUE);

    if (sky_on) {
        s16 want_sky = (s16)(bg_sky_top / TILE - 1);
        if (want_sky < 0)
            want_sky = 0;
        while (sky_row > want_sky)
            put_sky_row(--sky_row, DMA_QUEUE_COPY);
    }
    s16 va = (s16)(bg_sky_top & 0xFF);
    for (u8 c = PF_COL16; c < PF_COL16 + MAP_COLS; c++)
        vscroll_a[c] = va;
    VDP_setVerticalScrollTile(BG_A, 0, vscroll_a, SCROLL_COLS, DMA_QUEUE);

    if (pal_dirty) {
        pal_dirty = FALSE;
        /* Rotate shades 2-4 through each other. PAL3 is the sky's only
         * while there is one; the boss has it otherwise. */
        static const u8 rot[4][3] = {{0, 1, 2}, {1, 2, 0}, {2, 0, 1}, {1, 0, 2}};
        for (u8 p = 0; p < (sky_on && bg_sky_top > 0 ? CYCLED : 1); p++) {
            static u16 c[CYCLED][3];
            for (u8 i = 0; i < 3; i++)
                c[p][i] = shade[p][rot[cycle_phase][i]];
            PAL_setColors((u16)((PAL_GROUND + p) * 16 + 2), c[p], 3, DMA_QUEUE);
            /* A palette with no lamps leaves them as they are. */
            if (lamp[p][0])
                PAL_setColor((u16)((PAL_GROUND + p) * 16 + 13), (cycle_phase & 2) ? lamp[p][0] : LAMP_RED_DIM);
            if (lamp[p][1])
                PAL_setColor((u16)((PAL_GROUND + p) * 16 + 14), (cycle_phase & 1) ? lamp[p][1] : LAMP_GREEN_DIM);
        }
    }
}
