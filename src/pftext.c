#include "pftext.h"
#include "game.h"
#include "hud.h"
#include "overlay.h"
#include "sprites.h"
#include "vram.h"

#define COLS 24
#define ROWS HUD_ROWS
#define SLOTS_OWN VT_TEXT_ROWS
#define SLOTS (SLOTS_OWN + VT_OVERLAY_N / COLS)
/* Rows drawn into tiles a frame: a full row of text costs the 68000 up to 70
 * lines of the screen's time. */
#define RENDER_MAX 1
/* When the game's logic ends below this line of the screen, there is no time
 * left to draw text: it waits, at most LATE_MAX frames. A kill that completes
 * a chain is the case that matters, a busy frame and its popup at once. */
#define LATE_LINE 125
#define LATE_MAX 6

static u8 glyph[ROWS][COLS]; /* font_bits glyph, 0 a space */
static u8 color[ROWS][COLS];
static s8 slot_of[ROWS];
static bool dirty[ROWS], ready[ROWS];
static u8 groups[ROWS] __attribute__((aligned(4))); /* bit g: cells 4g-4g+3 have text */
static s8 slot_row[SLOTS];
static u8 slots;
volatile u8 pft_missing;

static u32 expand[256]; /* a byte of pixels as 8 nibbles of 0xF */
static u32 buf[RENDER_MAX][COLS * 8];

static u16 slot_vt(u8 s)
{
    return s < SLOTS_OWN ? (u16)(VT_TEXT + s * COLS) : (u16)(VT_OVERLAY + (s - SLOTS_OWN) * COLS);
}

void pft_init(void)
{
    for (u16 b = 0; b < 256; b++) {
        u32 v = 0;
        for (u8 x = 0; x < 8; x++)
            v = (v << 4) | ((b & (0x80 >> x)) ? 0xF : 0);
        expand[b] = v;
    }
    slots = SLOTS_OWN;
    for (u8 s = 0; s < SLOTS; s++)
        slot_row[s] = -1;
    pft_clear_all();
}

static void release(u8 row)
{
    if (slot_of[row] >= 0) {
        slot_row[(u8)slot_of[row]] = -1;
        slot_of[row] = -1;
    }
    ready[row] = FALSE;
}

void pft_clear_all(void)
{
    memset(glyph, 0, sizeof(glyph));
    for (u8 r = 0; r < ROWS; r++) {
        release(r);
        dirty[r] = FALSE;
        groups[r] = 0;
    }
}

static void changed(u8 row)
{
    u8 g = 0;
    for (u8 c = 0; c < COLS; c++)
        if (glyph[row][c])
            g |= (u8)(1 << (c >> 2));
    groups[row] = g;
    if (!g)
        release(row);
    dirty[row] = g != 0;
}

/* Text written again as it was (the HUD rewrites some every frame) changes
 * nothing, and is not drawn again. */
static bool set(u8 row, u8 col, u8 g, u8 c)
{
    if (glyph[row][col] == g && (color[row][col] == c || !g))
        return FALSE;
    glyph[row][col] = g;
    color[row][col] = c;
    return TRUE;
}

void pft_text(u8 col, u8 row, const char *s, u8 c)
{
    if (row >= ROWS)
        return;
    bool any = FALSE;
    for (; *s && col < COLS; col++, s++) {
        u8 ch = (u8)*s;
        any |= set(row, col, ch > 32 && ch < 128 ? (u8)(ch - 32) : 0, c);
    }
    if (any)
        changed(row);
}

void pft_fill(u8 col, u8 row, u8 n, u8 g, u8 c)
{
    if (row >= ROWS)
        return;
    bool any = FALSE;
    for (; n && col < COLS; col++, n--)
        any |= set(row, col, g, c);
    if (any)
        changed(row);
}

void pft_clear_row(u8 row)
{
    if (row >= ROWS || !groups[row])
        return;
    memset(glyph[row], 0, COLS);
    changed(row);
}

void pft_overlay(bool on)
{
    if (on) {
        if (ov_claim(OV_TEXT))
            slots = SLOTS;
        return;
    }
    for (u8 s = SLOTS_OWN; s < SLOTS; s++)
        if (slot_row[s] >= 0) {
            u8 r = (u8)slot_row[s];
            release(r);
            dirty[r] = TRUE;
        }
    slots = SLOTS_OWN;
    ov_release(OV_TEXT);
}

/* A row into its slot's tiles: fg on transparent, shadowed in entry 1. */
static void render(u8 row, u32 *out)
{
    for (u8 c = 0; c < COLS; c++) {
        if (!glyph[row][c]) {
            for (u8 y = 0; y < 8; y++)
                *out++ = 0;
            continue;
        }
        const u8 *bits = &font_bits[glyph[row][c] * 8];
        u32 fill = (u32)hud_color[color[row][c]] * 0x11111111;
        u8 prev = 0;
        for (u8 y = 0; y < 8; y++) {
            u8 b = bits[y];
            u8 sh = (u8)(((b >> 1) | prev | (prev >> 1)) & ~b);
            *out++ = (expand[b] & fill) | (expand[sh] & 0x11111111);
            prev = b;
        }
    }
    VDP_loadTileData(out - COLS * 8, slot_vt((u8)slot_of[row]), COLS, DMA_QUEUE);
}

void pft_draw(void)
{
    static u8 waited;
    u8 rendered = 0, missing = 0;
    u8 line = (u8)GET_VCOUNTER; /* 224 up: still in the vblank the frame began in */
    bool late = line >= LATE_LINE && line < SCREEN_H && waited < LATE_MAX;
    bool put_off = FALSE;
    for (u8 r = 0; r < ROWS; r++) {
        if (!groups[r]) {
            /* Most rows are empty, most of the time: four at once. */
            if (!(r & 3) && !*(const u32 *)&groups[r])
                r += 3;
            continue;
        }
        if (slot_of[r] < 0) {
            for (u8 s = 0; s < slots; s++)
                if (slot_row[s] < 0) {
                    slot_row[s] = (s8)r;
                    slot_of[r] = (s8)s;
                    dirty[r] = TRUE;
                    break;
                }
            if (slot_of[r] < 0) {
                missing++;
                continue;
            }
        }
        if (dirty[r] && late)
            put_off = TRUE;
        else if (dirty[r] && rendered < RENDER_MAX) {
            render(r, buf[rendered++]);
            dirty[r] = FALSE;
            ready[r] = TRUE;
        }
        if (!ready[r])
            continue;
        u16 attr = TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE, slot_vt((u8)slot_of[r]));
        for (u8 g = 0; g < COLS / 4; g++)
            if (groups[r] & (1 << g))
                spr_add(SG_TEXT, (s16)(PF_X + g * 32), (s16)(r * 8), SPRITE_SIZE(4, 1), (u16)(attr + g * 4));
    }
    waited = put_off ? (u8)(waited + 1) : 0;
    pft_missing = missing;
}
