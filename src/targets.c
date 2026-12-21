#include "boss.h"
#include "enemies.h"
#include "game.h"
#include "targets.h"
#include "util.h"

u8 tgt_n;
tgt_t tgt[TGT_N];
/* One box around them all: a shot nowhere near anything (most of them) is
 * one test, not one for each. */
static u8 all_x0, all_x1, all_y0, all_y1;

void tgt_clear(void)
{
    tgt_n = 0;
    all_x0 = all_y0 = 255;
    all_x1 = all_y1 = 0;
}

void tgt_add(s16 gx, s16 gy, u8 hw, u8 hh, u8 ref)
{
    if (tgt_n >= TGT_N)
        return;
    gx += BS_X;
    gy += BS_Y;
    s16 x0 = gx - hw, x1 = gx + hw, y0 = gy - hh, y1 = gy + hh;
    /* Only boxes that reach the visible playfield can be hit. */
    if (x1 < BS_X || x0 >= BS_X + PF_W || y1 < BS_Y || y0 >= BS_Y + PF_H)
        return;
    if (x0 < 0)
        x0 = 0;
    if (y0 < 0)
        y0 = 0;
    if (x1 > 255)
        x1 = 255;
    if (y1 > 255)
        y1 = 255;
    tgt_t *b = &tgt[tgt_n++];
    b->x0 = (u8)x0;
    b->x1 = (u8)x1;
    b->y0 = (u8)y0;
    b->y1 = (u8)y1;
    b->mx = (u8)((u16)(x0 + x1) >> 1);
    b->my = (u8)((u16)(y0 + y1) >> 1);
    b->ref = ref;
    b->shut = FALSE;
    if ((u8)x0 < all_x0)
        all_x0 = (u8)x0;
    if ((u8)x1 > all_x1)
        all_x1 = (u8)x1;
    if ((u8)y0 < all_y0)
        all_y0 = (u8)y0;
    if ((u8)y1 > all_y1)
        all_y1 = (u8)y1;
}

s8 tgt_hit(u8 bx, u8 by)
{
    if (by >= all_y1 || by < all_y0 || bx < all_x0 || bx >= all_x1)
        return -1;
    const tgt_t *b = tgt, *end = tgt + tgt_n;
    for (; b < end; b++)
        if (bx >= b->x0 && bx < b->x1 && by >= b->y0 && by < b->y1)
            return (s8)(b - tgt);
    return -1;
}

s8 tgt_hit2(u8 bx, u8 by, u8 by2)
{
    if (by >= all_y1 || by2 < all_y0 || bx < all_x0 || bx >= all_x1)
        return -1;
    const tgt_t *b = tgt, *end = tgt + tgt_n;
    for (; b < end; b++)
        if (bx >= b->x0 && bx < b->x1 && ((by >= b->y0 && by < b->y1) || (by2 >= b->y0 && by2 < b->y1)))
            return (s8)(b - tgt);
    return -1;
}

s8 tgt_nearest(u8 bx, u8 by)
{
    const tgt_t *best = NULL;
    u16 best_d = 0xFFFF;
    const tgt_t *b = tgt, *end = tgt + tgt_n;
    for (; b < end; b++) {
        if (b->shut)
            continue;
        u16 d = (u16)absdiff8(b->mx, bx) + absdiff8(b->my, by);
        if (d < best_d) {
            best_d = d;
            best = b;
        }
    }
    return best ? (s8)(best - tgt) : -1;
}

void tgt_damage(u8 i, u8 dmg)
{
    u8 ref = tgt[i].ref;
    if (ref == TGT_NONE)
        return;
    if (ref >= TGT_BOSS)
        boss_damage((u8)(ref - TGT_BOSS), dmg);
    else
        enemy_damage(ref, dmg);
}
