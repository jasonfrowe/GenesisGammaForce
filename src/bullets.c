#include "bullets.h"
#include "bg.h"
#include "fx.h"
#include "game.h"
#include "player.h"
#include "sprites.h"
#include "util.h"
#include "vram.h"

#define BL_N 64 /* MGF's SPR_BULLET_N; a power of two */

/* Bullet space, 8.8 fixed point; see game.h. */
static u16 bx[BL_N], by[BL_N];
static s16 bvx[BL_N], bvy[BL_N];
static u8 bkind[BL_N];
/* The sprite's tile, frame included (MGF's bframe; here set at launch and
 * on the animation frames rather than looked up for every bullet drawn). */
static u16 battr[BL_N];
static u8 next_free;
u8 bullet_count;

/* Each kind's first tile (MGF's kind_img): pink and blue are copies of the
 * same art in PAL0, where MGF switched palettes. */
static const u16 kind_vt[] = {
    0,
    VT_BULLET8_PINK + 0 * BULLET8_PINK_FT, /* ORB */
    VT_BULLET8_BLUE + 0 * BULLET8_BLUE_FT,
    VT_BULLET16_PINK,
    VT_BULLET16_BLUE,
    VT_BULLET8_PINK + 2 * BULLET8_PINK_FT, /* NEEDLE */
};

void bullets_reset(void)
{
    for (u8 i = 0; i < BL_N; i++)
        bkind[i] = BK_NONE;
    bullet_count = 0;
    next_free = 0;
}

void bullet_fire(s16 gx, s16 gy, u8 angle, u8 speed, u8 kind)
{
    s16 x = gx + BS_X, y = gy + BS_Y;
    if (x < 0 || x > 255 || y < 0 || y > 255)
        return;
    u8 i = next_free;
    for (u8 n = 0; n < BL_N; n++) {
        if (bkind[i] == BK_NONE)
            goto found;
        i = (u8)((i + 1) & (BL_N - 1));
    }
    return;
found:
    next_free = (u8)((i + 1) & (BL_N - 1));
    bullet_count++;
    bkind[i] = kind;
    battr[i] = kind_vt[kind];
    bx[i] = (u16)x << 8;
    by[i] = (u16)y << 8;
    bvx[i] = vel88(COS8(angle), speed);
    bvy[i] = vel88(SIN8(angle), speed);
}

void bullet_fan(s16 gx, s16 gy, u8 angle, u8 speed, u8 kind, u8 n, u8 step)
{
    u8 a = (u8)(angle - (u8)((n - 1) * step / 2));
    for (u8 i = 0; i < n; i++) {
        bullet_fire(gx, gy, a, speed, kind);
        a += step;
    }
}

static void kill(u8 i)
{
    bkind[i] = BK_NONE;
    bullet_count--;
}

#define BIG(k) ((k) == BK_PINK_BIG || (k) == BK_BLUE_BIG)

void bullets_update(void)
{
    u8 px = pl_bx, py = pl_by;
    bool vulnerable = player_vulnerable();
    bool anim = (frame_count & 7) == 0;
    u8 anim_frame = (u8)((frame_count >> 3) & 1);
    VDPSprite *e = spr_open(SG_BULLET), *end = spr_room_end(SG_BULLET);

    for (u8 i = 0; i < BL_N; i++) {
        u8 k = bkind[i];
        if (k == BK_NONE)
            continue;
        bx[i] += (u16)bvx[i];
        by[i] += (u16)bvy[i];
        u8 x = (u8)(bx[i] >> 8);
        u8 y = (u8)(by[i] >> 8);
        if (x < 20 || x > 236 || y < 2 || y > 250) {
            kill(i);
            continue;
        }
        /* A tower stops a bullet; half of them are checked each frame. */
        if (bg_hazard && ((i ^ frame_count) & 1) && bg_sky_hit_bs(x, y)) {
            kill(i);
            continue;
        }
        bool big = BIG(k);
        u8 r = big ? 5 : 3;
        if (sword_active && (BK_IS_PINK(k) || hyper_timer) && x >= sword_x0 && x < sword_x1 && y >= sword_y0 &&
            y < sword_y1) {
            sword_absorb();
            fx_spark(x, y);
            kill(i);
            continue;
        }
        if (vulnerable && absdiff8(x, px) < r && absdiff8(y, py) < r) {
            kill(i);
            player_hit();
            vulnerable = FALSE;
            continue;
        }
        if (anim && k != BK_NEEDLE)
            battr[i] = (u16)(kind_vt[k] + (big ? anim_frame * BULLET16_PINK_FT : anim_frame));
        if (e == end) {
            spr_dropped++;
            continue;
        }
        /* Bullet space to screen: x - BS_X + PF_X - half width, and the
         * VDP's 128 on each axis. */
        if (big) {
            e->y = (s16)((s16)y + (128 - BS_Y - 8));
            e->size = SPRITE_SIZE(2, 2);
            e->x = (s16)((s16)x + (128 + PF_X - BS_X - 8));
        } else {
            e->y = (s16)((s16)y + (128 - BS_Y - 4));
            e->size = SPRITE_SIZE(1, 1);
            e->x = (s16)((s16)x + (128 + PF_X - BS_X - 4));
        }
        e->attribut = battr[i];
        e++;
    }
    spr_close(SG_BULLET, e);
}

u8 bullets_cancel_all(void)
{
    u8 n = 0;
    for (u8 i = 0; i < BL_N; i++) {
        if (bkind[i] != BK_NONE) {
            if ((n & 3) == 0)
                fx_spark((u8)(bx[i] >> 8), (u8)(by[i] >> 8));
            kill(i);
            n++;
        }
    }
    return n;
}
