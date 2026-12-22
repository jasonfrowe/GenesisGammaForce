#include "util.h"
#include "bg.h"
#include "game.h"
#include "sprites.h"
#include "vram.h"

#define TILE 16
#define MAP_COLS 12
#define PF_COL (PF_X / 8)     /* first plane cell column of the playfield */
#define PF_COL16 (PF_X / 16)  /* first 16-pixel scroll column of the playfield */
#define SCROLL_COLS (SCREEN_W / 16)
#define MGF_PF_H 240          /* the playfield's height in MGF */
#define RING_ROWS 16          /* map rows a plane holds (32 cells) */
#define HULL_W_MAX 12         /* tiles across */
/* A map row takes some ten lines of the screen's time to write. Past this
 * line of the screen it is put off, until it is LAST_CALL pixels from view. */
#define LATE_LINE 190
#define LAST_CALL 4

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

/* The hull of a tile boss, on plane A: its map in RAM, since the fight
 * changes it, and the map rows the plane's ring holds, layer_lo and the 15
 * after it. Rows beyond the map are blank. */
static bool layer_on;
static const stage_gfx_t *layer;
static u16 layer_vt;
static u8 layer_map[HULL_MAP_MAX];
static s16 layer_x, layer_y; /* top left, game pixels */
static s16 layer_lo;
static u16 layer_dirty;      /* ring rows with a changed tile */
static s16 hscroll_a;

static s16 vscroll_b[SCROLL_COLS], vscroll_a[SCROLL_COLS];

/*
 * Palette cycling, as MGF's bg.c: by convention entries 2-4 of the ground
 * and sky palettes rotate (water shimmers, lights run) and 13-14 blink
 * (lamps), a step every 16 frames.
 */
#define CYCLED 2 /* PAL2 ground, PAL3 sky */
static u16 shade[CYCLED][3]; /* entries 2-4 */
static u16 lamp[CYCLED][2];  /* entries 13-14 */
static bool rotates[CYCLED]; /* 2-4 do */
static u8 cycle_timer, cycle_phase;
static bool pal_dirty;
/* MGF's dim lamps, (80, 10, 20) and (30, 90, 70), in Genesis levels. */
#define LAMP_RED_DIM RGB3_3_3_TO_VDPCOLOR(2, 0, 1)
#define LAMP_GREEN_DIM RGB3_3_3_TO_VDPCOLOR(1, 2, 2)

/* The ground colours that fade: how bright they are, in sixteenths. */
#define FADE_MAX 8
#define FADE_MIN 5
static u16 fade_from, fade_to;
static u8 fade_level;

void bg_set_fade(u16 from, u16 to)
{
    fade_from = from;
    fade_to = to;
}

/* Every 16 frames, as the palettes cycle (the divide is too dear for more). */
static void fade(void)
{
    if (!gfx->fade_n || !fade_to || bg_distance <= fade_from)
        return;
    u8 lv = FADE_MIN;
    if (bg_distance < fade_to)
        lv = (u8)(16 - (u16)((bg_distance - fade_from) * (16 - FADE_MIN)) / (u16)(fade_to - fade_from));
    if (lv == fade_level)
        return;
    fade_level = lv;
    static u16 out[FADE_MAX];
    const u16 *pal = gfx->pal_ground + gfx->fade_first;
    for (u8 i = 0; i < gfx->fade_n; i++) {
        /* Three bits a channel: blue rounds up and the others down, or the
         * dark blues turn green and the clouds brown. */
        u16 c = (u16)(((((pal[i] >> 9) & 7) * lv + 15) >> 4) << 9);
        c |= (u16)(((((pal[i] >> 5) & 7) * lv) >> 4) << 5);
        c |= (u16)(((((pal[i] >> 1) & 7) * lv) >> 4) << 1);
        out[i] = c;
    }
    PAL_setColors((u16)(PAL_GROUND * 16 + gfx->fade_first), out, gfx->fade_n, DMA_QUEUE);
}

/*
 * Flares (stage_gfx_t's flare_a): two groups of sky tiles drawn in the sky
 * palette's entries 5-7 (A) and 8-10 (B), which this sets as they go. Each
 * group lies dark, a filament, then flickers faster and faster in warning,
 * then erupts, then fades; B half a cycle behind A, so they take turns. The
 * clock turns every other frame, as on the Atari 7800: at MGF's pace, twice
 * this, they changed too often.
 */
#define FLARE_WARN 136
#define FLARE_ERUPT 216
#define FLARE_FADE 244
enum
{
    FL_DARK,
    FL_WARN,
    FL_ERUPT,
    FL_FADE,
};
#define RGB(r, g, b) RGB3_3_3_TO_VDPCOLOR(r, g, b)
static const u16 flare_rgb[4][3] = {
    [FL_DARK] = {RGB(3, 0, 0), RGB(3, 1, 0), RGB(4, 1, 0)},
    [FL_WARN] = {RGB(5, 2, 0), RGB(6, 3, 0), RGB(7, 4, 1)},
    [FL_ERUPT] = {RGB(6, 1, 0), RGB(7, 5, 2), RGB(7, 7, 6)},
    [FL_FADE] = {RGB(5, 2, 0), RGB(6, 3, 1), RGB(7, 4, 2)},
};
static u16 flare_t;
static u8 flare_state[2];

static u8 flare_phase(u8 t)
{
    if (t < FLARE_WARN)
        return FL_DARK;
    if (t < FLARE_ERUPT) /* flicker, faster toward the end */
        return (t & (t < FLARE_WARN + 40 ? 8 : 4)) ? FL_WARN : FL_DARK;
    return t < FLARE_FADE ? FL_ERUPT : FL_FADE;
}

static void flares(void)
{
    flare_t++;
    for (u8 g = 0; g < 2; g++) {
        u8 st = flare_phase((u8)((flare_t >> 1) + g * 128));
        if (st == flare_state[g])
            continue;
        flare_state[g] = st;
        PAL_setColors((u16)(PAL_SKY * 16 + 5 + g * 3), flare_rgb[st], 3, DMA_QUEUE);
    }
}

/* The ground's palette whitened, by steps up to halfway:
 * worked out as the stage loads. */
static u16 pale_pal[BG_PALE][16];
static u8 pale;

static void make_pale(void)
{
    const u16 *pal = gfx->pal_ground;
    for (u8 k = 0; k < BG_PALE; k++) {
        for (u8 i = 0; i < 16; i++) {
            u16 out = 0;
            for (u8 sh = 1; sh < 12; sh += 4) { /* red, green, blue: 3 bits each */
                u8 v = (u8)((pal[i] >> sh) & 7);
                out |= (u16)((v + ((7 - v) * (k + 1) + 3) / 6) << sh);
            }
            pale_pal[k][i] = i ? out : pal[0];
        }
    }
    pale = 0;
}

void bg_pale(u8 level)
{
    if (level == pale)
        return;
    pale = level;
    const u16 *pal = level ? pale_pal[level - 1] : gfx->pal_ground;
    PAL_setPalette(PAL_GROUND, pal, DMA_QUEUE);
    /* The colours that move go on from here. */
    memcpy(shade[0], pal + 2, sizeof(shade[0]));
    lamp[0][0] = pal[13];
    lamp[0][1] = pal[14];
    pal_dirty = TRUE;
}

static void capture(void)
{
    flare_t = 0;
    flare_state[0] = flare_state[1] = FL_FADE + 1; /* neither: set both */
    fade_level = 16;
    make_pale();
    for (u8 p = 0; p < CYCLED; p++) {
        const u16 *pal = p ? gfx->pal_sky : gfx->pal_ground;
        if (!pal) {
            memset(shade[p], 0, sizeof(shade[p]));
            memset(lamp[p], 0, sizeof(lamp[p]));
            rotates[p] = FALSE;
            continue;
        }
        rotates[p] = TRUE;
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
                        bool prio, TransferMethod tm)
{
    u16 top[MAP_COLS * 2], bot[MAP_COLS * 2];
    const u8 *ids = &map[r * MAP_COLS];
    u16 attr = TILE_ATTR_FULL(pal, prio, FALSE, FALSE, base);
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
    put_map_row(BG_B, gfx->ground_map, gfx->ground_cells, r, ground_vt, PAL_GROUND, FALSE, tm);
}

static void put_sky_row(s16 r, TransferMethod tm)
{
    /* High priority: over the ground units, whose sprites are low (sprites.h). */
    put_map_row(BG_A, gfx->sky_map, gfx->sky_cells, r, bg_sky_vt, PAL_SKY, TRUE, tm);
}

u16 bg_load(const stage_gfx_t *g, u16 gap)
{
    gfx = g;
    /* All of plane A, under the panels too: a text screen (screen.c) fills
     * it, and a hull's sideways scroll would bring what is left into view. */
    VDP_clearPlane(BG_A, TRUE);
    PAL_setPalette(PAL_GROUND, g->pal_ground, CPU);
    VDP_setBackgroundColor(PAL_GROUND * 16); /* entry 0, the stage's backdrop */
    ground_vt = VT_STAGE;
    tiles_dma(g->ground_tiles, ground_vt, g->ground_tiles_n);
    bg_sky_vt = (u16)(ground_vt + g->ground_tiles_n + gap);
    if (g->sky_rows) {
        PAL_setPalette(PAL_SKY, g->pal_sky, CPU);
        tiles_dma(g->sky_tiles, bg_sky_vt, g->sky_tiles_n);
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
    spr_over_sky = FALSE;
    VDP_clearTileMapRect(BG_A, PF_COL, 0, MAP_COLS * 2, RING_ROWS * 2);
}

/* Write hull map row r into its two cell rows of plane A's ring. */
static void put_layer_row(s16 r)
{
    u16 cells[2][HULL_W_MAX * 2];
    u8 w = layer->hull_w;
    if (r < 0 || r >= layer->hull_h) {
        memset(cells, 0, sizeof(cells));
    } else {
        const u8 *ids = &layer_map[r * w];
        /* Low priority: under the boss's own sprites. No ground unit is left
         * by the time a boss comes. */
        u16 attr = TILE_ATTR_FULL(PAL_BOSS, FALSE, FALSE, FALSE, layer_vt);
        for (u8 c = 0; c < w; c++) {
            const u16 *k = &layer->hull_cells[ids[c] * 4];
            cells[0][c * 2] = attr + k[0];     /* TL */
            cells[1][c * 2] = attr + k[1];     /* BL */
            cells[0][c * 2 + 1] = attr + k[2]; /* TR */
            cells[1][c * 2 + 1] = attr + k[3]; /* BR */
        }
    }
    u16 row = (u16)((r & (RING_ROWS - 1)) * 2);
    VDP_setTileMapDataRow(BG_A, cells[0], row, PF_COL, w * 2, DMA_QUEUE_COPY);
    VDP_setTileMapDataRow(BG_A, cells[1], (u16)(row + 1), PF_COL, w * 2, DMA_QUEUE_COPY);
}

u16 bg_layer_load(const stage_gfx_t *g, u16 vt)
{
    layer = g;
    layer_vt = vt;
    VDP_loadTileData(g->hull_tiles, vt, g->hull_tiles_n, DMA_QUEUE);
    memcpy(layer_map, g->hull_map, (u16)(g->hull_w * g->hull_h));
    /* Its colours that move, in PAL3 from now on. */
    memcpy(shade[1], g->pal_boss + 2, sizeof(shade[1]));
    rotates[1] = (g->hull_cycle & HULL_ROTATE) != 0;
    lamp[1][0] = g->hull_cycle & HULL_LAMP_R ? g->pal_boss[13] : 0;
    lamp[1][1] = g->hull_cycle & HULL_LAMP_G ? g->pal_boss[14] : 0;
    return (u16)(vt + g->hull_tiles_n);
}

void bg_layer_show(void)
{
    bg_sky_end();
    layer_on = TRUE;
    layer_dirty = 0;
    layer_x = 0;
    layer_y = (s16)(-layer->hull_h * TILE); /* just above the screen */
    layer_lo = layer->hull_h;               /* the plane is blank, as are these rows */
}

void bg_layer_move(s16 gx, s16 gy)
{
    layer_x = gx;
    layer_y = gy;
}

void bg_layer_tile(u8 col, u8 row, u8 t)
{
    layer_map[row * layer->hull_w + col] = t;
    s16 k = (s16)(row - layer_lo);
    if (k >= 0 && k < RING_ROWS)
        layer_dirty |= (u16)(1 << (row & (RING_ROWS - 1)));
}

u8 bg_layer_at(u8 col, u8 row)
{
    return layer_map[row * layer->hull_w + col];
}

bool bg_layer_pixel(s16 gx, s16 gy)
{
    gx -= layer_x;
    gy -= layer_y;
    if (gx < 0 || gy < 0 || gx >= layer->hull_w * TILE || gy >= layer->hull_h * TILE)
        return FALSE;
    u8 id = bg_layer_at((u8)(gx >> 4), (u8)(gy >> 4));
    /* The tile's cells go down, then across. */
    u16 k = layer->hull_cells[id * 4 + ((gx & 8) >> 2) + ((gy & 8) >> 3)];
    return (layer->hull_tiles[k * 8 + (gy & 7)] >> (28 - ((gx & 7) << 2))) & 15;
}

void bg_layer_hide(void)
{
    if (!layer_on)
        return;
    layer_on = FALSE;
    VDP_clearTileMapRect(BG_A, PF_COL, 0, (u16)(layer->hull_w * 2), RING_ROWS * 2);
}

void bg_screen_clear(void)
{
    bg_sky_end();
    bg_layer_hide();
    memset(vscroll_b, 0, sizeof(vscroll_b));
    memset(vscroll_a, 0, sizeof(vscroll_a));
    hscroll_a = 0;
    VDP_setVerticalScrollTile(BG_B, 0, vscroll_b, SCROLL_COLS, CPU);
    VDP_setVerticalScrollTile(BG_A, 0, vscroll_a, SCROLL_COLS, CPU);
    VDP_setHorizontalScrollTile(BG_A, 0, &hscroll_a, 1, CPU);
    VDP_clearPlane(BG_B, TRUE);
    VDP_clearPlane(BG_A, TRUE);
}

/* Write one map row, if any needs it: the one above the screen, written
 * before it shows, or one with a changed tile. A row takes the 68000 some ten
 * lines of the screen's time, so a big crater's second row waits a frame. */
static void layer_commit(void)
{
    s16 want = (s16)(((-layer_y) >> 4) - 1); /* the map row above the top of the screen */
    while (layer_lo > want) {
        layer_lo--;
        layer_dirty |= (u16)(1 << (layer_lo & (RING_ROWS - 1)));
    }
    while (layer_lo < want) {
        layer_dirty |= (u16)(1 << (layer_lo & (RING_ROWS - 1))); /* the ring row layer_lo + 16 gets */
        layer_lo++;
    }
    if (!layer_dirty)
        return;
    for (u8 k = 0; k < RING_ROWS; k++) {
        s16 r = (s16)(layer_lo + k);
        u16 bit = (u16)(1 << (r & (RING_ROWS - 1)));
        if (layer_dirty & bit) {
            layer_dirty &= (u16)~bit;
            put_layer_row(r);
            return;
        }
    }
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

const u16 *bg_clear_rows;
u8 bg_sky_fine;
const u16 bg_col_bit[16] = {1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384, 32768};
_Static_assert(BS_X == 32 && BS_Y == 8 && PF_W == 192 && PF_H == 224, "bg_sky_hit_bs() has them as numbers");

/* Call when bg_sky_top has moved. */
static void find_clear_rows(void)
{
    if (bg_hazard) {
        bg_clear_rows = &gfx->sky_clear[(u16)bg_sky_top >> 4];
        bg_sky_fine = (u8)(bg_sky_top & 15);
    }
}

bool bg_flare_hit(s16 gx, s16 gy)
{
    if (flare_state[0] != FL_ERUPT && flare_state[1] != FL_ERUPT)
        return FALSE;
    if (!sky_on || gx < 0 || gx >= PF_W || gy < 0 || gy >= PF_H)
        return FALSE;
    u8 tile = gfx->sky_map[((u16)(bg_sky_top + gy) >> 4) * MAP_COLS + ((u16)gx >> 4)];
    if (tile < gfx->flare_a)
        return FALSE;
    return flare_state[tile >= gfx->flare_b] == FL_ERUPT;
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

    bg_layer_hide();
    /* The sky starts at the bottom of its map, or plane A is empty. It
     * starts where MGF's 240 lines had it at the top of the screen, not the
     * bottom: the waves were planned to fly clear of its towers from there
     * (MGF's airpath.py). */
    sky_on = gfx->sky_rows != 0;
    spr_over_sky = sky_on;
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
    find_clear_rows();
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
    if (sky_on && gfx->flare_a)
        flares();
    if (bg_sky_top <= 0)
        bg_hazard = FALSE; /* the sky's last screen is empty */
    find_clear_rows();

    /* Palette cycling: water shimmers, lights run, lamps blink. */
    if (++cycle_timer >= 16) {
        cycle_timer = 0;
        cycle_phase = (u8)((cycle_phase + 1) & 3);
        pal_dirty = TRUE;
        fade();
    }
    return px;
}

/* An even number of scroll columns, two at a time. */
static inline void fill_columns(s16 *to, s16 v, u8 n)
{
    u32 two = ((u32)(u16)v << 16) | (u16)v, *p = (u32 *)to;
    for (n >>= 1; n; n--)
        *p++ = two;
}

void bg_commit(void)
{
    /* Keep one row written above the top of the screen. */
    s16 want = (s16)(view_top / TILE - 1);
    if (want < 0)
        want = 0;
    /* One row a frame: when the sky needs one too it waits for the next, a
     * whole row ahead as they both are. A frame already late (a kill that
     * completes a chain) writes none. */
    u8 line = (u8)GET_VCOUNTER;
    bool late = line >= LATE_LINE && line < SCREEN_H;
    bool wrote = top_row > want && (!late || (view_top & (TILE - 1)) < LAST_CALL);
    if (wrote)
        put_row(--top_row, DMA_QUEUE_COPY);

    s16 v = (s16)(view_top & 0xFF);
    fill_columns(&vscroll_b[PF_COL16], v, MAP_COLS);
    VDP_setVerticalScrollTile(BG_B, 0, vscroll_b, SCROLL_COLS, DMA_QUEUE);

    if (sky_on) {
        s16 want_sky = (s16)(bg_sky_top / TILE - 1);
        if (want_sky < 0)
            want_sky = 0;
        if (sky_row > want_sky && !wrote && (!late || (bg_sky_top & (TILE - 1)) < LAST_CALL))
            put_sky_row(--sky_row, DMA_QUEUE_COPY);
    }
    if (layer_on)
        layer_commit();
    /* The hull moves sideways too, on plane A's one horizontal scroll. Every
     * column scrolls alike, those under the panels too: the scrolled plane's
     * columns no longer line up with the playfield's. */
    s16 va = (s16)((layer_on ? -layer_y : bg_sky_top) & 0xFF);
    fill_columns(vscroll_a, va, SCROLL_COLS);
    s16 ha = layer_on ? layer_x : 0;
    if (ha != hscroll_a) {
        hscroll_a = ha;
        VDP_setHorizontalScrollTile(BG_A, 0, &hscroll_a, 1, DMA_QUEUE);
    }
    VDP_setVerticalScrollTile(BG_A, 0, vscroll_a, SCROLL_COLS, DMA_QUEUE);

    if (pal_dirty) {
        pal_dirty = FALSE;
        /* Rotate shades 2-4 through each other. PAL3 is the sky's only
         * while there is one, or a hull's; other bosses keep it still. */
        static const u8 rot[4][3] = {{0, 1, 2}, {1, 2, 0}, {2, 0, 1}, {1, 0, 2}};
        for (u8 p = 0; p < (layer_on || (sky_on && bg_sky_top > 0) ? CYCLED : 1); p++) {
            static u16 c[CYCLED][3];
            if (rotates[p]) {
                for (u8 i = 0; i < 3; i++)
                    c[p][i] = shade[p][rot[cycle_phase][i]];
                PAL_setColors((u16)((PAL_GROUND + p) * 16 + 2), c[p], 3, DMA_QUEUE);
            }
            /* A palette with no lamps leaves them as they are. */
            if (lamp[p][0])
                PAL_setColor((u16)((PAL_GROUND + p) * 16 + 13), (cycle_phase & 2) ? lamp[p][0] : LAMP_RED_DIM);
            if (lamp[p][1])
                PAL_setColor((u16)((PAL_GROUND + p) * 16 + 14), (cycle_phase & 1) ? lamp[p][1] : LAMP_GREEN_DIM);
        }
    }
}
