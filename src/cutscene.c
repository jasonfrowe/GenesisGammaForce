// The story: AtariGammaForce's cutscenes, from story/ (gtools/import_story.py).
#include "util.h"
#include "cutscene.h"
#include "game.h"
#include "gen/story.h"
#include "input.h"
#include "music.h"
#include "gen/gfx.h"
#include "gen/pictures.h"
#include "picture.h"
#include "screen.h"
#include "sfx.h"

/*
 * A scene is a picture, or a speaker's portrait, over teletype text, as on
 * the 7800: a letter a frame; a button finishes the page, then turns it.
 * Start skips the scene (not on the 7800).
 *
 * Not the 7800's either: the scene fades in from black and out to it, and
 * so does a page with a different look (a page with the same keeps its art,
 * and only the text goes); a portrait slides in from the left with its
 * header (rows 0-15 scroll on their own); the teletype ticks.
 *
 *   0-15  the picture (up to 320 x 128, centred: most are 320 x 96), or
 *         the portrait (80 x 112) and the briefing's two header lines
 *   16    the hazard stripe
 *   17    the callsign
 *   19-26 8 lines
 *
 * It is all on plane A. The art goes where the stage's was: a 7800 picture
 * on PAL2; a portrait (the concept art's, gen/pictures.h; the 7800's were
 * 32 x 48) on PAL2 and PAL3; a picture drawn again for the Genesis on PAL1-3,
 * its tiles also over the panel font and the resident sprites (main.c
 * loads them again after the scene). All of them draw with PAL0 too, which
 * the text uses and which stays. The header's big letters go in the overlay.
 */
#define PAL_PICTURE PAL2
#define VT_PORTRAIT VT_SCREEN
#define VT_PICTURE (VT_PORTRAIT + 2 * PIC_PORTRAIT_TILES)
_Static_assert(VT_PICTURE + PICTURE_TILES <= VT_STAGE_END, "a picture's tiles overrun the stage's");
#define HIRES_SPLIT (VT_STAGE_END - VT_PICTURE)
_Static_assert(HIRES_TILES <= HIRES_SPLIT + (VT_OVERLAY - VT_FONT), "a full picture's tiles overrun");

#define TEXT_COL 2
#define HEAD_COL 12 /* 14 letters of two columns end at 39 */
#define PROMPT_COL 38

volatile u8 no_cutscenes;

static const story_scene_t *scene;
static u8 page;
static const char *text; /* the next letter; its end: the page is all there */
static u8 row, col;
static bool amber; /* the callsign's row */
static u8 prompt_timer;
static u8 tick, step[8]; /* import_story.py's MAX_ANIMS */

/* Fading: the palettes the page is drawn in, and how the fade goes. */
enum
{
    FADE_NONE,
    FADE_IN,
    FADE_OUT_PAGE, /* then the next page */
    FADE_OUT_END,  /* then the scene is over */
};
#define FADE_SCENE 16 /* frames */
#define FADE_PAGE 8
#define SLIDE 96 /* pixels a portrait comes in from */
static u8 fade;
static u16 target[64];
static const u16 black[64];
static s16 slide; /* rows 0-15's scroll, to 0 */
static s16 hs[28];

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

static void draw_page(void)
{
    const story_page_t *pg = &scene->pages[page];
    /* The last page of the same look keeps its art: only the text goes. */
    bool same = page && scene->pages[page - 1].who == pg->who;
    bool picture = pg->who == STORY_PICTURE;
    row = 17;
    if (same) {
        scr_clear(row, (u8)(28 - row));
    } else {
        scr_clear(0, 28);
        if (picture) {
            if (scene->hires)
                pic_map(scene->hires, BG_A, 0, (u8)((16 - scene->hires->h) >> 1), VT_PICTURE, HIRES_SPLIT, VT_FONT);
            else
                put_picture(&scene->pic, VT_PICTURE, PAL_PICTURE, 0, 2, 40, 12);
        } else {
            u16 vt = (u16)(VT_PORTRAIT + pg->who * PIC_PORTRAIT_TILES);
            pic_map(&pic_portraits[pg->who], BG_A, 1, 1, vt, 0xFFFF, vt);
            vt = scr_big(HEAD_COL, 5, scene->head[0], INK_AMBER, PAL_FIRE, VT_OVERLAY);
            scr_big(HEAD_COL, 8, scene->head[1], INK_WHITE, PAL_FIRE, vt);
        }
        scr_stripe(16);
        slide = picture ? 0 : -SLIDE;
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
    scr_char(col++, row, c, amber ? INK_AMBER : INK_WHITE);
}

static void fade_start(u8 kind, u16 frames)
{
    fade = kind;
    if (kind == FADE_IN) {
        PAL_initFade(0, 63, black, target, frames);
    } else {
        PAL_getColors(0, target, 64);
        PAL_initFade(0, 63, target, black, frames);
    }
}

/* Draw the page in the dark, then fade it in. The colours it doesn't set
 * are the last page's (saved as that faded out): the screen is off while
 * they are back, so that nothing shows. */
static void fade_in_page(u16 frames)
{
    VDP_setEnable(FALSE);
    PAL_setColors(0, target, 64, CPU);
    draw_page();
    PAL_getColors(0, target, 64);
    PAL_setColors(0, black, 64, CPU);
    fade_start(FADE_IN, frames);
    VDP_setEnable(TRUE);
    frame_loaded = TRUE; /* a whole page drawn */
}

/* A new page: in the same look, at once; else through black. */
static void start_page(void)
{
    if (scene->pages[page - 1].who == scene->pages[page].who)
        draw_page();
    else
        fade_start(FADE_OUT_PAGE, FADE_PAGE);
}

static void scroll_top(void)
{
    if (!slide)
        return;
    slide -= (s16)((slide - 7) >> 3); /* eases in: an eighth of the way a frame */
    if (slide > 0)
        slide = 0;
    for (u8 r = 0; r < 16; r++)
        hs[r] = slide;
    VDP_setHorizontalScrollTile(BG_A, 0, hs, 16, DMA_QUEUE);
}

/* An animation's colour: a 7800 picture's entry is in PAL2; a picture drawn
 * again has the entry in each of its three palettes. */
static void anim_set(const story_anim_t *a, u16 colour)
{
    if (!scene->hires) {
        PAL_setColor((u16)(PAL_PICTURE * 16 + a->entry), colour);
        return;
    }
    for (u16 p = PAL1; p <= PAL3; p++)
        PAL_setColor((u16)(p * 16 + a->entry), colour);
}

/* The picture's moving colours. */
static void animate(void)
{
    if (fade || !scene->anim_n || scene->pages[page].who != STORY_PICTURE || ++tick < scene->rate)
        return;
    tick = 0;
    for (u8 i = 0; i < scene->anim_n; i++) {
        const story_anim_t *a = &scene->anim[i];
        if (step[i] + 1 < a->n)
            step[i]++;
        else if (!a->once)
            step[i] = 0;
        anim_set(a, a->seq[step[i]]);
    }
}

void cutscene_start(u8 n)
{
    scene = &story_scenes[n];
    page = 0;
    tick = 0;
    memset(step, 0, sizeof(step));
    scr_open();
    VDP_setScrollingMode(HSCROLL_TILE, VSCROLL_COLUMN);
    memset(hs, 0, sizeof(hs));
    VDP_setHorizontalScrollTile(BG_B, 0, hs, 28, CPU);
    if (scene->hires)
        pic_load(scene->hires, VT_PICTURE, HIRES_SPLIT, VT_FONT);
    else
        tiles_dma(scene->pic.tiles, VT_PICTURE, scene->pic.tiles_n);
    for (u8 i = 0; i < 2; i++)
        pic_load(&pic_portraits[i], (u16)(VT_PORTRAIT + i * PIC_PORTRAIT_TILES), 0xFFFF, 0);
    draw_page();
    for (u8 i = 0; i < scene->anim_n; i++)
        anim_set(&scene->anim[i], scene->anim[i].seq[0]);
    PAL_getColors(0, target, 64);
    PAL_setColors(0, black, 64, CPU);
    fade_start(FADE_IN, FADE_SCENE);
    for (u8 r = 0; r < 28; r++)
        hs[r] = r < 16 ? slide : 0;
    VDP_setHorizontalScrollTile(BG_A, 0, hs, 28, CPU);
    scr_show();
    music_play(n == SCENE_EPILOGUE ? music_epilogue
               : n == 0            ? music_prologue
               : scene->head[0]    ? music_briefing
                                   : music_actbreak);
}

/* The scroll as the game has it (bg.c). The scene faded every palette to
 * black: PAL0 is the game's own, back here (the stage brings PAL2-3, and
 * main.c's restore_vram() PAL1). The fade's last step is still in the DMA
 * queue, all 64 colours black: it goes now, or at the vblank it would
 * blacken what the stage sets. */
static void finish(void)
{
    DMA_flushQueue();
    PAL_setPalette(PAL_FIRE, pal_fire, CPU);
    VDP_setScrollingMode(HSCROLL_PLANE, VSCROLL_COLUMN);
    memset(hs, 0, sizeof(hs));
    VDP_setHorizontalScrollTile(BG_A, 0, hs, 1, CPU);
    VDP_setHorizontalScrollTile(BG_B, 0, hs, 1, CPU);
}

bool cutscene_update(void)
{
    animate();
    scroll_top();
    if (fade) {
        bool going = PAL_doFadeStep();
        if (fade == FADE_OUT_END) {
            if (going)
                return TRUE;
            finish();
            return FALSE;
        }
        if (fade == FADE_OUT_PAGE) {
            if (!going)
                fade_in_page(FADE_PAGE);
            return TRUE;
        }
        if (!going)
            fade = FADE_NONE;
        /* Fading in: the text types already. */
    }
    if (in_pressed & IN_START) {
        fade_start(FADE_OUT_END, FADE_SCENE);
        return TRUE;
    }
    bool fire = (in_pressed & IN_FIRE) != 0;
    if (*text) {
        /* A tick every other letter. */
        if (*text > ' ' && (col & 1))
            sfx_enemy(SFX_BLIP, SFX_PRI_FIRE);
        type();
        if (fire) {
            while (*text)
                type();
            frame_loaded = TRUE;
        }
        return TRUE;
    }
    if (fire) {
        if (++page >= scene->pages_n) {
            fade_start(FADE_OUT_END, FADE_SCENE);
            return TRUE;
        }
        start_page();
        frame_loaded = TRUE;
        return TRUE;
    }
    /* All there: a mark blinks for the button. */
    if ((prompt_timer++ & 15) == 0)
        scr_char(PROMPT_COL, 26, (prompt_timer & 16) ? ' ' : '>', INK_AMBER);
    return TRUE;
}
