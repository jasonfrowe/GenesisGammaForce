#include "sprites.h"
#include "game.h"

/* Room per group, and where each group's entries start in spr_stage. The
 * caps are what MGF's lists held (the hyper sword and its beam are 18
 * sprites here, MGF's 4 doubled ones). */
const u8 spr_cap[SG_COUNT] = {
    [SG_TEXT] = 56, [SG_BULLET] = 64, [SG_FX] = 16, [SG_PLAYER] = 40,
    [SG_SHOT] = 32, [SG_ENEMY] = 24, [SG_BOSS] = 24, [SG_GROUND] = 16,
};
#define STAGE_N (56 + 64 + 16 + 40 + 32 + 24 + 24 + 16)
const u16 spr_base[SG_COUNT] = {
    [SG_TEXT] = 0, [SG_BULLET] = 56, [SG_FX] = 120, [SG_PLAYER] = 136,
    [SG_SHOT] = 176, [SG_ENEMY] = 208, [SG_BOSS] = 232, [SG_GROUND] = 256,
};
/* Who keeps their sprites when there are too many: first to last. */
static const u8 spr_keep[SG_COUNT] = {SG_TEXT, SG_PLAYER, SG_BOSS, SG_BULLET, SG_ENEMY, SG_GROUND, SG_SHOT, SG_FX};
VDPSprite spr_stage[STAGE_N];
u8 spr_n[SG_COUNT];
static u8 rot[SG_COUNT]; /* where each group started last frame */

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
        if (px <= -32 || px >= SCREEN_W || py <= -32 || py >= SCREEN_H)
            continue;
        spr_add(group, px, py, p->size, (u16)(attr + p->tile));
    }
}

void spr_end(void)
{
    u8 take[SG_COUNT];
    u8 room = SPR_MAX;
    for (u8 k = 0; k < SG_COUNT; k++) {
        u8 g = spr_keep[k], cnt = spr_n[g];
        take[g] = cnt > room ? room : cnt;
        if (cnt > room)
            spr_dropped += (u16)(cnt - room);
        room = (u8)(room - take[g]);
    }
    u32 *out = (u32 *)vdpSpriteCache;
    u8 total = 0;
    for (u8 g = 0; g < SG_COUNT; g++) {
        u8 cnt = spr_n[g], n = take[g];
        if (!n)
            continue;
        /* Each group starts one further on each frame (no divide: the
         * 68000's takes 140 cycles). */
        u8 idx = (u8)(rot[g] + 1);
        if (idx >= cnt)
            idx = 0;
        rot[g] = idx;
        const u32 *src = (const u32 *)&spr_stage[spr_base[g]];
        for (u8 k = 0; k < n; k++) {
            const u32 *e = src + idx * 2;
            /* The first long is y, size and link: link each to the next as
             * it is copied. */
            *out++ = (e[0] & 0xFFFFFF00) | ++total;
            *out++ = e[1];
            if (++idx == cnt)
                idx = 0;
        }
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
