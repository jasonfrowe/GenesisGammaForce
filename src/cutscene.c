// The story: AtariGammaForce's cutscenes, from story/ (gtools/import_story.py).
#include "cutscene.h"
#include "bg.h"
#include "game.h"
#include "gen/story.h"
#include "input.h"
#include "music.h"
#include "vram.h"

/*
 * A scene is a picture, or a speaker's portrait, over teletype text, as on
 * the 7800: a letter a frame; a button finishes the page, then turns it.
 * Start skips the scene (not on the 7800).
 *
 *   a picture page            a portrait page
 *    0-11  the picture         1-6   the portrait, two header lines
 *    12    the hazard stripe   8     the stripe
 *    14    the callsign        10    the callsign
 *    16-26 11 lines            12-26 15 lines
 *
 * It is all on plane A. The art goes where the stage's was, on PAL2 (the
 * picture) and PAL3 (the portrait); the text is on PAL0, which stays. The
 * header's big letters go in the overlay.
 */
#define PAL_PICTURE PAL2
#define PAL_PORTRAIT PAL3
#define GLYPHS 64 /* ASCII 32-95 */
#define VT_WHITE VT_STAGE
#define VT_AMBER (VT_WHITE + GLYPHS)
#define VT_STRIPE (VT_AMBER + GLYPHS)
#define VT_PORTRAIT (VT_STRIPE + 1)
#define VT_PICTURE (VT_PORTRAIT + 2 * PORTRAIT_TILES)
_Static_assert(VT_PICTURE + PICTURE_TILES <= VT_STAGE_END, "a picture's tiles overrun the stage's");

#define TEXT_COL 2
#define HEAD_COL 11 /* 14 letters of two columns end at 39 */
#define PROMPT_COL 38

volatile u8 no_cutscenes;

static const story_scene_t *scene;
static u8 page;
static const char *text; /* the next letter; its end: the page is all there */
static u8 row, col;
static bool amber; /* the callsign's row */
static u8 prompt_timer;
static u8 tick, step[4];

/* PAL0 entries for a glyph's rows, top to bottom: lit from above. */
static const u8 ink_white[8] = {8, 8, 8, 8, 5, 5, 4, 4};
static const u8 ink_amber[8] = {12, 12, 12, 12, 11, 11, 11, 11};

static u32 glyph_row(u8 bits, u8 ink)
{
    u32 v = 0;
    for (u8 x = 0; x < 8; x++)
        v = (v << 4) | ((bits & (0x80 >> x)) ? ink : 0);
    return v;
}

static void load_font(void)
{
    u32 t[8];
    for (u8 g = 0; g < GLYPHS; g++) {
        for (u8 y = 0; y < 8; y++)
            t[y] = glyph_row(font_bits[g * 8 + y], ink_white[y]);
        VDP_loadTileData(t, (u16)(VT_WHITE + g), 1, CPU);
        for (u8 y = 0; y < 8; y++)
            t[y] = glyph_row(font_bits[g * 8 + y], ink_amber[y]);
        VDP_loadTileData(t, (u16)(VT_AMBER + g), 1, CPU);
    }
    /* Hazard stripes, amber and black. */
    for (u8 y = 0; y < 8; y++) {
        u32 v = 0;
        for (u8 x = 0; x < 8; x++)
            v = (v << 4) | (y == 0 || y == 7 ? 0 : ((x + y) & 4) ? 12 : 1);
        t[y] = v;
    }
    VDP_loadTileData(t, VT_STRIPE, 1, CPU);
}

/* A header line in letters twice the size, from vt. Returns the next tile. */
static u16 big_text(const char *s, u8 c, u8 r, const u8 *ink, u16 vt)
{
    for (; *s; s++, c += 2) {
        const u8 *bits = &font_bits[(u8)(*s - 32) * 8];
        u32 t[4][8]; /* TL BL TR BR */
        for (u8 y = 0; y < 16; y++) {
            u8 b = bits[y >> 1];
            u16 w = 0;
            for (u8 x = 0; x < 8; x++)
                if (b & (0x80 >> x))
                    w |= (u16)(0xC000 >> (x * 2));
            t[y >> 3][y & 7] = glyph_row((u8)(w >> 8), ink[y >> 1]);
            t[2 + (y >> 3)][y & 7] = glyph_row((u8)w, ink[y >> 1]);
        }
        VDP_loadTileData(t[0], vt, 4, CPU);
        VDP_fillTileMapRectInc(BG_A, TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE, vt), c, r, 1, 2);
        VDP_fillTileMapRectInc(BG_A, TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE, vt + 2), (u16)(c + 1), r, 1, 2);
        vt += 4;
    }
    return vt;
}

static void put_picture(const story_picture_t *p, u16 vt, u16 pal, u8 c, u8 r, u8 w, u8 h)
{
    u16 cells[40];
    const u16 *m = p->map;
    u16 attr = TILE_ATTR_FULL(pal, FALSE, FALSE, FALSE, vt);
    for (u8 y = 0; y < h; y++) {
        for (u8 x = 0; x < w; x++)
            cells[x] = (u16)(attr + *m++);
        VDP_setTileMapDataRow(BG_A, cells, (u16)(r + y), c, w, CPU);
    }
    PAL_setPalette(pal, p->pal, CPU);
}

static void start_page(void)
{
    const story_page_t *pg = &scene->pages[page];
    /* The last page of the same look keeps its art: only the text goes. */
    bool same = page && scene->pages[page - 1].who == pg->who;
    bool picture = pg->who == STORY_PICTURE;
    row = picture ? 14 : 10;
    if (same) {
        VDP_clearTileMapRect(BG_A, 0, row, 40, (u16)(28 - row));
    } else {
        VDP_clearTileMapRect(BG_A, 0, 0, 40, 28);
        if (picture) {
            put_picture(&scene->pic, VT_PICTURE, PAL_PICTURE, 0, 0, 40, 12);
        } else {
            put_picture(&story_portraits[pg->who], (u16)(VT_PORTRAIT + pg->who * PORTRAIT_TILES), PAL_PORTRAIT,
                        TEXT_COL, 1, 8, 6);
            u16 vt = big_text(scene->head[0], HEAD_COL, 2, ink_amber, VT_OVERLAY);
            big_text(scene->head[1], HEAD_COL, 4, ink_white, vt);
        }
        VDP_fillTileMapRect(BG_A, TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE, VT_STRIPE), 0, picture ? 12 : 8, 40, 1);
    }
    text = pg->text;
    col = TEXT_COL;
    amber = TRUE;
    prompt_timer = 0;
}

static void type(void)
{
    char c = *text++;
    if (c == '\n') {
        row += amber ? 2 : 1;
        col = TEXT_COL;
        amber = FALSE;
        return;
    }
    VDP_setTileMapXY(BG_A, TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE,
                                         (amber ? VT_AMBER : VT_WHITE) + (u8)(c - 32)), col++, row);
}

/* The picture's moving colours. */
static void animate(void)
{
    if (!scene->anim_n || scene->pages[page].who != STORY_PICTURE || ++tick < scene->rate)
        return;
    tick = 0;
    for (u8 i = 0; i < scene->anim_n; i++) {
        const story_anim_t *a = &scene->anim[i];
        if (step[i] + 1 < a->n)
            step[i]++;
        else if (!a->once)
            step[i] = 0;
        PAL_setColor((u16)(PAL_PICTURE * 16 + a->entry), a->seq[step[i]]);
    }
}

void cutscene_start(u8 n)
{
    scene = &story_scenes[n];
    page = 0;
    tick = 0;
    memset(step, 0, sizeof(step));
    VDP_setEnable(FALSE);
    bg_screen_clear();
    VDP_setBackgroundColor(0);
    load_font();
    VDP_loadTileData(scene->pic.tiles, VT_PICTURE, scene->pic.tiles_n, DMA);
    for (u8 i = 0; i < 2; i++)
        VDP_loadTileData(story_portraits[i].tiles, (u16)(VT_PORTRAIT + i * PORTRAIT_TILES),
                         story_portraits[i].tiles_n, DMA);
    start_page();
    for (u8 i = 0; i < scene->anim_n; i++)
        PAL_setColor((u16)(PAL_PICTURE * 16 + scene->anim[i].entry), scene->anim[i].seq[0]);
    VDP_setEnable(TRUE);
    frame_loaded = TRUE;
    music_play(n == SCENE_EPILOGUE ? music_epilogue
               : n == 0            ? music_prologue
               : scene->head[0]    ? music_briefing
                                   : music_actbreak);
}

bool cutscene_update(void)
{
    animate();
    if (in_pressed & IN_START)
        return FALSE;
    bool fire = (in_pressed & IN_FIRE) != 0;
    if (*text) {
        type();
        if (fire) {
            while (*text)
                type();
            frame_loaded = TRUE;
        }
        return TRUE;
    }
    if (fire) {
        if (++page >= scene->pages_n)
            return FALSE;
        start_page();
        frame_loaded = TRUE;
        return TRUE;
    }
    /* All there: a mark blinks for the button. */
    if ((prompt_timer++ & 15) == 0)
        VDP_setTileMapXY(BG_A, TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE,
                                             (prompt_timer & 16) ? VT_WHITE : VT_AMBER + '>' - 32), PROMPT_COL, 26);
    return TRUE;
}
