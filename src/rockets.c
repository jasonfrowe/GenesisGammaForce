#include "rockets.h"
#include "bg.h"
#include "boss.h"
#include "game.h"
#include "gen/gfx.h"
#include "player.h"
#include "sfx.h"
#include "sprites.h"
#include "stage.h"
#include "targets.h"
#include "vram.h"

#define FIRST 512       /* pixels scrolled before the first */
#define EVERY 150       /* frames between launches... */
#define EVERY_BOSS 250  /* ...and in the boss fight */
#define WAIT 48         /* frames of warning */
#define NOSE 12         /* pixels of it that show meanwhile */
#define RISE 40         /* Q4 pixels a frame */

enum
{
    RK_NONE,
    RK_WAIT,
    RK_RISE,
};

/* One at a time: it is gone before the next is due. */
static u8 state, wait, timer;
static s16 rx, ry; /* its middle's x and its nose's y (Q4), game space */

void rockets_reset(void)
{
    state = RK_NONE;
    timer = 0;
    /* No stage has both, so it borrows the snow's four tiles. */
    VDP_loadTileData(stage->rockets ? spr_rocket : spr_snow, VT_SNOW, 4, DMA_QUEUE);
}

void rockets_update(void)
{
    if (!stage->rockets)
        return;
    bool fight = stage_phase == SP_BOSS && boss_fighting();
    if (fight || (stage_phase == SP_WAVES && bg_distance >= FIRST)) {
        if (++timer >= (fight ? EVERY_BOSS : EVERY)) {
            timer = 0;
            if (pl_state == PL_ALIVE && state == RK_NONE) {
                state = RK_WAIT;
                wait = WAIT;
                rx = pl_x >> 4;
                if (rx < 8)
                    rx = 8;
                if (rx > PF_W - 8)
                    rx = PF_W - 8;
                ry = Q4(PF_H - NOSE);
                sfx_enemy(SFX_HISS, SFX_PRI_EVENT);
            }
        }
    }
    if (state == RK_NONE)
        return;

    u8 pal = PAL_FIRE;
    s16 y = ry >> 4;
    if (state == RK_WAIT) {
        if (wait & 4)
            pal = PAL_ENEMY; /* its body is yellow there, red here */
        if (--wait == 0)
            state = RK_RISE;
    } else {
        ry -= RISE;
        y = ry >> 4;
        if (y <= -32) {
            state = RK_NONE;
            return;
        }
        u8 t = tgt_n;
        tgt_add(rx, y + 13, 5, 13, TGT_NONE);
        if (tgt_n != t)
            tgt[t].shut = TRUE; /* nothing homes on it */
        s16 dx = (pl_x >> 4) - rx, dy = (pl_y >> 4) - y;
        if (dx > -8 && dx < 8 && dy > -4 && dy < 28)
            player_hit();
    }
    u16 attr = TILE_ATTR_FULL(pal, FALSE, FALSE, FALSE, VT_SNOW);
    spr_add(SG_ENEMY, PF_X + rx - 8, y, SPRITE_SIZE(1, 4), attr);
    spr_add(SG_ENEMY, PF_X + rx, y, SPRITE_SIZE(1, 4), attr | TILE_ATTR_HFLIP_MASK);
}
