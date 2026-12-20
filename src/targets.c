#include "boss.h"
#include "enemies.h"
#include "game.h"
#include "targets.h"
#include "util.h"

u8 tgt_n;
u8 tgt_x0[TGT_N], tgt_x1[TGT_N], tgt_y0[TGT_N], tgt_y1[TGT_N];
u8 tgt_ref[TGT_N];
/* The boxes again, each in one long, for the hit tests: 32 shots against
 * 48 boxes is the most the 68000 does in a frame, and this walks them
 * with one pointer where the arrays take an index each. */
typedef struct
{
    u8 x0, x1, y0, y1;
} box_t;
static box_t box[TGT_N];

void tgt_clear(void)
{
    tgt_n = 0;
}

void tgt_add(s16 gx, s16 gy, u8 hw, u8 hh, u8 ref)
{
    if (tgt_n >= TGT_N)
        return;
    s16 x0 = gx + BS_X - hw, x1 = gx + BS_X + hw;
    s16 y0 = gy + BS_Y - hh, y1 = gy + BS_Y + hh;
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
    u8 i = tgt_n++;
    tgt_x0[i] = (u8)x0;
    tgt_x1[i] = (u8)x1;
    tgt_y0[i] = (u8)y0;
    tgt_y1[i] = (u8)y1;
    tgt_ref[i] = ref;
    box[i] = (box_t){(u8)x0, (u8)x1, (u8)y0, (u8)y1};
}

s8 tgt_hit(u8 bx, u8 by)
{
    const box_t *b = box, *end = box + tgt_n;
    for (; b < end; b++)
        if (bx >= b->x0 && bx < b->x1 && by >= b->y0 && by < b->y1)
            return (s8)(b - box);
    return -1;
}

s8 tgt_hit2(u8 bx, u8 by, u8 by2)
{
    const box_t *b = box, *end = box + tgt_n;
    for (; b < end; b++)
        if (bx >= b->x0 && bx < b->x1 && ((by >= b->y0 && by < b->y1) || (by2 >= b->y0 && by2 < b->y1)))
            return (s8)(b - box);
    return -1;
}

s8 tgt_nearest(u8 bx, u8 by)
{
    s8 best = -1;
    u16 best_d = 0xFFFF;
    for (u8 i = 0; i < tgt_n; i++) {
        u8 cx = (u8)((tgt_x0[i] >> 1) + (tgt_x1[i] >> 1));
        u8 cy = (u8)((tgt_y0[i] >> 1) + (tgt_y1[i] >> 1));
        u16 d = (u16)absdiff8(cx, bx) + absdiff8(cy, by);
        if (d < best_d) {
            best_d = d;
            best = (s8)i;
        }
    }
    return best;
}

void tgt_damage(u8 i, u8 dmg)
{
    u8 ref = tgt_ref[i];
    if (ref >= TGT_BOSS)
        boss_damage((u8)(ref - TGT_BOSS), dmg);
    else
        enemy_damage(ref, dmg);
}
