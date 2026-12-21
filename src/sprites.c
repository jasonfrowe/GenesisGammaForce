#include "sprites.h"
#include "game.h"
#include "vram.h"

/* Room per group, and where each group's entries start in spr_stage. The
 * caps are what MGF's lists held (the hyper sword and its beam are 18
 * sprites here, MGF's 4 doubled ones). */
const u8 spr_cap[SG_COUNT] = {
    [SG_TEXT] = 56, [SG_BULLET] = 64, [SG_FX] = 16, [SG_PLAYER] = 40,
    [SG_SHOT] = 32, [SG_ENEMY] = 24, [SG_BOSS] = 24, [SG_GROUND] = 16, [SG_SNOW] = 12,
};
#define STAGE_N (56 + 64 + 16 + 40 + 32 + 24 + 24 + 16 + 12)
const u16 spr_base[SG_COUNT] = {
    [SG_TEXT] = 0, [SG_BULLET] = 56, [SG_FX] = 120, [SG_PLAYER] = 136,
    [SG_SHOT] = 176, [SG_ENEMY] = 208, [SG_BOSS] = 232, [SG_GROUND] = 256, [SG_SNOW] = 272,
};
/* Who keeps their sprites when there are too many: first to last. */
static const u8 spr_keep[SG_COUNT] = {SG_TEXT, SG_PLAYER, SG_BOSS, SG_BULLET, SG_ENEMY, SG_GROUND, SG_SHOT, SG_FX, SG_SNOW};
VDPSprite spr_stage[STAGE_N];
u8 spr_n[SG_COUNT];
static u8 rot[SG_COUNT]; /* where each group started last frame */
/* Groups whose sprites lie over each other in a set order (a turret on its
 * wing): these never turn, or the parts would swap places every frame. */
static const bool spr_layered[SG_COUNT] = {[SG_PLAYER] = TRUE, [SG_BOSS] = TRUE};
bool spr_over_sky;
#define MASKS 14 /* two columns of 32x32 sprites, 224 lines of them */

volatile u8 spr_count;
volatile u16 spr_dropped;

#ifdef PROFILE
volatile u16 spr_line_over;
volatile u8 spr_line_peak;
static u8 line_n[SCREEN_H];

static void count_lines(void)
{
    memset(line_n, 0, sizeof(line_n));
    for (u8 i = 0; i < spr_count; i++) {
        const VDPSprite *e = &vdpSpriteCache[i];
        s16 y0 = (s16)(e->y - 128), y1 = (s16)(y0 + ((e->size & 3) + 1) * 8);
        if (y0 < 0)
            y0 = 0;
        if (y1 > SCREEN_H)
            y1 = SCREEN_H;
        for (s16 l = y0; l < y1; l++)
            line_n[l]++;
    }
    u8 peak = spr_line_peak;
    u16 over = 0;
    for (u16 l = 0; l < SCREEN_H; l++) {
        u8 c = line_n[l];
        if (c > peak)
            peak = c;
        if (c > 20)
            over++;
    }
    spr_line_peak = peak;
    spr_line_over += over;
}
#endif

void spr_begin(void)
{
    memset(spr_n, 0, sizeof(spr_n));
}

void spr_put(u8 group, s16 x, s16 y, const layout_t *lay, u16 attr, bool hflip)
{
    const piece_t *p = lay->p;
    if (hflip)
        attr |= TILE_ATTR_HFLIP_MASK;
    for (u8 k = 0; k < lay->n; k++, p++) {
        s16 px, py = (s16)(y + p->dy);
        if (hflip) {
            u8 pw = (u8)((((p->size >> 2) & 3) + 1) * 8);
            px = (s16)(x + lay->w - p->dx - pw);
        } else {
            px = (s16)(x + p->dx);
        }
        if (px <= PF_X - 32 || px >= PF_X + PF_W || py <= -32 || py >= SCREEN_H)
            continue;
        spr_add(group, px, py, p->size, (u16)(attr + p->tile));
    }
}

/* The masks (sprites.h), first in the list while there is a sky. SGDK's
 * solid tiles 1-15 and the font's space after them are 16 opaque tiles; the
 * panel over them hides what colours they are. */
_Static_assert(VT_FONT == 16, "the masks use tiles 1-16");
static void put_masks(void)
{
    VDPSprite *e = vdpSpriteCache;
    for (u8 k = 0; k < MASKS; k++, e++) {
        e->y = (s16)(128 + (k >> 1) * 32);
        e->size = SPRITE_SIZE(4, 4);
        e->link = (u8)(k + 1);
        e->attribut = TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE, 1);
        e->x = (s16)(128 + (k & 1 ? PF_X + PF_W : PF_X - 32));
    }
}

/* n sprites into the VDP's list, high's bits set in each. The first long of
 * a sprite is y, size and, last byte, link: each links to the next. */
static u32 *copy(u32 *out, const u32 *e, u8 n, u8 *total, u32 high)
{
    u8 link = *total;
    *total = (u8)(link + n);
    do {
        *out++ = *e++;
        ((u8 *)out)[-1] = ++link;
        *out++ = *e++ | high;
    } while (--n);
    return out;
}

void spr_end(void)
{
    u8 take[SG_COUNT];
    static bool masked; /* the masks are in the list from last frame */
    u8 room = SPR_MAX, total = 0;
    if (spr_over_sky) {
        if (!masked)
            put_masks();
        /* Mended every frame: a frame with nothing but masks ended the list
         * at the last one, which hid every sprite from then on. */
        vdpSpriteCache[MASKS - 1].link = MASKS;
        room = SPR_MAX - MASKS;
        total = MASKS;
    }
    masked = spr_over_sky;
    for (u8 k = 0; k < SG_COUNT; k++) {
        u8 g = spr_keep[k], cnt = spr_n[g];
        take[g] = cnt > room ? room : cnt;
        if (cnt > room)
            spr_dropped += (u16)(cnt - room);
        room = (u8)(room - take[g]);
    }
    u32 *out = (u32 *)&vdpSpriteCache[total];
    for (u8 g = 0; g < SG_COUNT; g++) {
        u8 cnt = spr_n[g], n = take[g];
        if (!n)
            continue;
        /* Each group starts one further on each frame (no divide: the
         * 68000's takes 140 cycles). */
        u8 idx = (u8)(rot[g] + 1);
        if (idx >= cnt || spr_layered[g])
            idx = 0;
        rot[g] = idx;
        /* From idx to the group's end, then round to its first ones. */
        const u32 *src = (const u32 *)&spr_stage[spr_base[g]];
        u8 head = (u8)(cnt - idx);
        if (head > n)
            head = n;
        u32 high = spr_over_sky && g != SG_GROUND ? (u32)TILE_ATTR_PRIORITY_MASK << 16 : 0;
        out = copy(out, src + idx * 2, head, &total, high);
        if (n > head)
            out = copy(out, src, (u8)(n - head), &total, high);
    }
    if (total == 0) {
        /* The VDP always reads the first entry: park it off the screen. */
        out[0] = 0;
        out[1] = 0;
        total = 1;
    } else {
        out[-2] &= 0xFFFFFF00; /* the last ends the list */
    }
    spr_count = total;
#ifdef PROFILE
    count_lines();
#endif
    VDP_updateSprites(total, DMA_QUEUE);
}
