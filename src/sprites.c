#include "sprites.h"
#include "game.h"

/* Room per group (the list takes at most SPR_MAX of them in all), and
 * where each group's entries start in spr_stage. */
const u8 spr_cap[SG_COUNT] = {8, 24, 32, 64, 32, 24};
const u8 spr_base[SG_COUNT] = {0, 8, 32, 64, 128, 160};
#define STAGE_N 184
VDPSprite spr_stage[STAGE_N];
u8 spr_n[SG_COUNT];
static u8 turn;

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

void spr_end(void)
{
    u32 *out = (u32 *)vdpSpriteCache;
    u8 total = 0;
    turn++;
    for (u8 g = 0; g < SG_COUNT && total < SPR_MAX; g++) {
        u8 cnt = spr_n[g];
        if (!cnt)
            continue;
        u8 room = (u8)(SPR_MAX - total);
        if (cnt > room)
            spr_dropped += (u16)(cnt - room);
        u8 take = cnt > room ? room : cnt;
        u8 idx = (u8)(turn % cnt);
        const u32 *src = (const u32 *)&spr_stage[spr_base[g]];
        for (u8 k = 0; k < take; k++) {
            const u32 *e = src + idx * 2;
            *out++ = e[0];
            *out++ = e[1];
            if (++idx == cnt)
                idx = 0;
        }
        total = (u8)(total + take);
    }
    if (total == 0) {
        /* The VDP always reads the first entry: park it off the screen. */
        out[0] = 0;
        out[1] = 0;
        total = 1;
    }
    /* Link them in order; the last ends the list. */
    VDPSprite *s = vdpSpriteCache;
    for (u8 i = 1; i < total; i++, s++)
        s->link = i;
    s->link = 0;
    spr_count = total;
#ifdef PROFILE
    count_lines();
#endif
    VDP_updateSprites(total, DMA_QUEUE);
}
