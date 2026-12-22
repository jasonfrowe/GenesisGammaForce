#include "util.h"
#include "hud.h"
#include "pftext.h"
#include "vram.h"

static u8 glyph_index(u8 c)
{
    switch (c) {
    case GLYPH_VLINE2: return FONT_CPBA;
    case GLYPH_HLINE2: return FONT_CPCD;
    case GLYPH_BLOCK: return FONT_CPDB;
    case GLYPH_HALF: return FONT_CPDD;
    case GLYPH_DOT: return FONT_CPFA;
    }
    return c >= 32 && c < 128 ? (u8)(c - 32) : 0;
}

static inline u16 cell(u8 glyph, u8 fg)
{
    return TILE_ATTR_FULL(PAL_FIRE, TRUE, FALSE, FALSE, VT_FONT + hud_glyph[fg][glyph_index(glyph)]);
}

/*
 * The panels' cells are written to plane B straight through the VDP's data
 * port. SGDK's VDP_setTileMapDataRow() costs about 1500 cycles a call
 * (MGF poked its XRAM for nothing), and a score change redraws a dozen
 * cells. Interrupts don't touch the VDP here, so this needs no locking.
 */
static inline void plane_at(u8 col, u8 row)
{
    *(vu32 *)VDP_CTRL_PORT = VDP_WRITE_VRAM_ADDR((u32)VDP_BG_B + (((u16)row << 6) + col) * 2);
}

static inline void plane_put(u16 v)
{
    *(vu16 *)VDP_DATA_PORT = v;
}

static void plane_row(u8 col, u8 row, const u16 *buf, u8 n)
{
    plane_at(col, row);
    while (n--)
        plane_put(*buf++);
}

static inline bool on_panel(u8 col)
{
    return col < HUD_PF_COL || col >= HUD_RIGHT;
}

void hud_init(void)
{
    tiles_dma(font_panel, VT_FONT, FONT_PANEL_TILES);
    pft_init();
    hud_frame();
}

void hud_frame(void)
{
    u16 blank = cell(' ', HC_WHITE);
    VDP_fillTileMapRect(BG_B, blank, 0, 0, HUD_PANEL_W, HUD_ROWS);
    VDP_fillTileMapRect(BG_B, blank, HUD_RIGHT, 0, HUD_COLS - HUD_RIGHT, HUD_ROWS);
    /* Inner border of each panel, CP437 double vertical line. */
    VDP_fillTileMapRect(BG_B, cell(GLYPH_VLINE2, HC_BORDER), HUD_PANEL_W - 1, 0, 1, HUD_ROWS);
    VDP_fillTileMapRect(BG_B, cell(GLYPH_VLINE2, HC_BORDER), HUD_RIGHT, 0, 1, HUD_ROWS);
    pft_clear_all();
}

void hud_text(u8 col, u8 row, const char *s, u8 fg, u8 bg)
{
    (void)bg; /* the panel's background, or transparent over the playfield */
    if (!on_panel(col)) {
        pft_text((u8)(col - HUD_PF_COL), row, s, fg);
        return;
    }
    u16 buf[HUD_COLS];
    u8 n = 0;
    while (*s && col + n < HUD_COLS)
        buf[n++] = cell((u8)*s++, fg);
    plane_row(col, row, buf, n);
}

void hud_fill(u8 col, u8 row, u8 n, u8 glyph, u8 fg, u8 bg)
{
    (void)bg;
    if (!on_panel(col))
        pft_fill((u8)(col - HUD_PF_COL), row, n, glyph_index(glyph), fg);
    else
        VDP_fillTileMapRect(BG_B, cell(glyph, fg), col, row, n, 1);
}

void hud_center(u8 row, const char *s, u8 fg)
{
    u8 n = (u8)strlen(s);
    hud_text((u8)(HUD_PF_COL + (24 - n) / 2), row, s, fg, HC_CLEAR);
}

void hud_clear_row(u8 row)
{
    pft_clear_row(row);
}

void hud_digits(u8 col, u8 row, const u8 *digits, u8 n, u8 fg)
{
    char buf[16];
    for (u8 i = 0; i < n; i++)
        buf[i] = (char)('0' + digits[i]);
    buf[n] = 0;
    hud_text(col, row, buf, fg, HC_PANEL);
}

void hud_u16(u8 col, u8 row, u16 v, u8 width, u8 fg, u8 bg)
{
    char buf[6];
    u8 i = 5;
    buf[5] = 0;
    do {
        buf[--i] = (char)('0' + v % 10);
        v /= 10;
    } while (v && i);
    while (i > 5 - width)
        buf[--i] = ' ';
    hud_text(col, row, buf + i, fg, bg);
}

void hud_bar(u8 col, u8 row, u8 width, u8 filled, u8 fg)
{
    /* Each cell shows full (0xDB), half (0xDD) or empty (0xFA). filled is in half cells. */
    u16 buf[HUD_COLS];
    for (u8 i = 0; i < width; i++) {
        if (filled >= 2) {
            buf[i] = cell(GLYPH_BLOCK, fg);
            filled -= 2;
        } else if (filled == 1) {
            filled = 0;
            buf[i] = cell(GLYPH_HALF, fg);
        } else {
            buf[i] = cell(GLYPH_DOT, HC_DIM);
        }
    }
    plane_row(col, row, buf, width);
}

void hud_gfx(u8 col, u8 row, u16 vt, u8 w, u8 h, u8 pal)
{
    u16 attr = TILE_ATTR_FULL(pal, TRUE, FALSE, FALSE, vt);
    for (u8 y = 0; y < h; y++) {
        plane_at(col, (u8)(row + y));
        for (u8 x = 0; x < w; x++)
            plane_put((u16)(attr + x * h + y));
    }
}

void hud_blank(u8 col, u8 row, u8 w, u8 h)
{
    VDP_fillTileMapRect(BG_B, cell(' ', HC_WHITE), col, row, w, h);
}
