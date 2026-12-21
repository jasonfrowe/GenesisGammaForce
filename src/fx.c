#include "fx.h"
#include "game.h"
#include "sprites.h"
#include "vram.h"

#define FX_N 14 /* MGF's SPR_FX_N */
#define FX_TICKS 4 /* frames per animation frame */

static s16 fx_x[FX_N], fx_y[FX_N]; /* screen top left */
static u8 fx_kind[FX_N];          /* 0 free, 1 small, 2 big, 3 spark */
static u8 fx_frame[FX_N], fx_tick[FX_N];
static u8 fx_next;

void fx_reset(void)
{
    for (u8 i = 0; i < FX_N; i++)
        fx_kind[i] = 0;
}

static u8 alloc(void)
{
    for (u8 n = 0; n < FX_N; n++) {
        u8 i = fx_next;
        fx_next = (u8)(fx_next + 1 == FX_N ? 0 : fx_next + 1);
        if (fx_kind[i] == 0)
            return i;
    }
    /* All busy: recycle the next one. */
    u8 i = fx_next;
    fx_next = (u8)(fx_next + 1 == FX_N ? 0 : fx_next + 1);
    return i;
}

static void start(u8 i, u8 kind, s16 x, s16 y)
{
    fx_kind[i] = kind;
    fx_frame[i] = 0;
    fx_tick[i] = 0;
    fx_x[i] = x;
    fx_y[i] = y;
}

void fx_explode(s16 gx, s16 gy, u8 big)
{
    u8 h = big ? 16 : 8;
    start(alloc(), big ? 2 : 1, (s16)(PF_X + gx - h), (s16)(gy - h));
}

void fx_spark(u8 bx, u8 by)
{
    start(alloc(), 3, (s16)((s16)bx + (PF_X - BS_X - 8)), (s16)((s16)by - (BS_Y + 8)));
}

void fx_update(u8 scroll)
{
    for (u8 i = 0; i < FX_N; i++) {
        u8 k = fx_kind[i];
        if (k == 0)
            continue;
        if (++fx_tick[i] >= (k == 3 ? 2 : FX_TICKS)) {
            fx_tick[i] = 0;
            u8 last = k == 3 ? 2 : (k == 2 ? EXPL32_FRAMES : EXPL16_FRAMES);
            if (++fx_frame[i] >= last) {
                fx_kind[i] = 0;
                continue;
            }
        }
        fx_y[i] += scroll;
        if (fx_x[i] <= PF_X - 32 || fx_x[i] >= PF_X + PF_W)
            continue; /* behind a panel */
        if (k == 2)
            spr_add(SG_FX, fx_x[i], fx_y[i], SPRITE_SIZE(4, 4),
                    TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE, VT_EXPL32 + fx_frame[i] * EXPL32_FT));
        else
            spr_add(SG_FX, fx_x[i], fx_y[i], SPRITE_SIZE(2, 2),
                    TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE, VT_EXPL16 + fx_frame[i] * EXPL16_FT));
    }
}
