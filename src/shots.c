#include "shots.h"
#include "bg.h"
#include "fx.h"
#include "game.h"
#include "player.h"
#include "sprites.h"
#include "targets.h"
#include "util.h"
#include "vram.h"

#define SH_N 32 /* MGF's SPR_SHOT_N */

static u16 sx[SH_N], sy[SH_N]; /* bullet space 8.8 */
static s16 svx[SH_N], svy[SH_N];
static u8 skind[SH_N], slife[SH_N], sang[SH_N], sspeed[SH_N], sref[SH_N];
static u16 sattr[SH_N]; /* the sprite's tile and flip (MGF set it at launch) */
static u8 snext;

/* The 8x8 shot frames (MGF's SHOT8_ indices). */
#define SHOT8_SPREAD 0
#define SHOT8_HOMING 2
#define SHOT8_SPARK 4
#define SHOT8_BACK 6
#define SHOT8_ATTR(f) TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE, VT_SHOT8 + (f))

/*
 * Damage per hit. Tuned against the Vulcan (3 per bolt every 4 frames,
 * 45 per second, every 3 from LV4), the strongest weapon:
 *   Spread  1 x 5 orbs every 10 frames  30/s if all hit, ~18/s typical
 *   Homing  1 x 2 darts every 24 frames  5/s, but it never misses
 *   Back    1 per side shot
 *   Missile 3 per locked target, one sweep of the lock-on ring at a time
 */
/* Missiles hit hard enough to destroy small fry in one: darts, wasps,
 * saucers and ground turrets. */
static const u8 kind_dmg[] = {0, 3, 1, 1, 1, 0, 8};

void shots_reset(void)
{
    for (u8 i = 0; i < SH_N; i++)
        skind[i] = SK_NONE;
}

static s8 alloc(void)
{
    for (u8 n = 0; n < SH_N; n++) {
        u8 i = snext;
        snext = (u8)(snext + 1 == SH_N ? 0 : snext + 1);
        if (skind[i] == SK_NONE)
            return (s8)i;
    }
    return -1;
}

u8 shots_count(u8 kind)
{
    u8 n = 0;
    for (u8 i = 0; i < SH_N; i++)
        if (skind[i] == kind)
            n++;
    return n;
}

static void set_velocity(u8 i)
{
    svx[i] = vel88(COS8(sang[i]), sspeed[i]);
    svy[i] = vel88(SIN8(sang[i]), sspeed[i]);
}

/* The weapon that fired each shot, to credit its kills, and its damage. */
static u8 sweap[SH_N], sdmg[SH_N];

/* Spread orbs fade after this many frames, about 175 pixels, which keeps a
 * levelled-up Spread within the shot slots. */
#define SPREAD_LIFE 32

void shot_fire(u8 kind, u8 bx, u8 by, u8 angle, u8 speed)
{
    s8 j = alloc();
    if (j < 0)
        return;
    u8 i = (u8)j;
    skind[i] = kind;
    sweap[i] = pl_weapon;
    sdmg[i] = kind_dmg[kind];
    if (kind == SK_SPREAD && wp_level[WP_SPREAD] >= 3)
        sdmg[i] = 2; /* from LV4 orbs hit harder instead of coming faster */
    sx[i] = (u16)bx << 8;
    sy[i] = (u16)by << 8;
    sang[i] = angle;
    sspeed[i] = speed;
    slife[i] = kind == SK_HOMING ? 90 : kind == SK_SPREAD ? SPREAD_LIFE : 255;
    set_velocity(i);
    switch (kind) {
    case SK_VULCAN:
        sattr[i] = TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE, VT_VULCAN);
        break;
    case SK_SPREAD:
        sattr[i] = SHOT8_ATTR(SHOT8_SPREAD);
        break;
    case SK_HOMING:
        sattr[i] = SHOT8_ATTR(SHOT8_HOMING);
        break;
    case SK_BACK:
        sattr[i] = SHOT8_ATTR(SHOT8_BACK);
        break;
    }
}

void shot_spark(u8 bx, u8 by)
{
    s8 j = alloc();
    if (j < 0)
        return;
    u8 i = (u8)j;
    skind[i] = SK_SPARK;
    slife[i] = 1;
    sx[i] = (u16)bx << 8;
    sy[i] = (u16)by << 8;
    svx[i] = svy[i] = 0;
    sattr[i] = (u16)(SHOT8_ATTR(SHOT8_SPARK + (rng8() & 1)) | ((rng8() & 1) ? TILE_ATTR_HFLIP_MASK : 0));
}

void shot_missile(u8 bx, u8 by, u8 angle, u8 ref)
{
    s8 j = alloc();
    if (j < 0)
        return;
    u8 i = (u8)j;
    skind[i] = SK_MISSILE;
    sweap[i] = WP_MISSILE;
    sdmg[i] = kind_dmg[SK_MISSILE];
    sx[i] = (u16)bx << 8;
    sy[i] = (u16)by << 8;
    sang[i] = angle;
    sspeed[i] = 24; /* launches slow, then accelerates */
    slife[i] = 120;
    sref[i] = ref;
    set_velocity(i);
    sattr[i] = TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE, VT_MISSILE);
}

/* Index of the target box belonging to ref this frame, or -1. */
static s8 find_ref(u8 ref)
{
    for (u8 t = 0; t < tgt_n; t++)
        if (tgt_ref[t] == ref)
            return (s8)t;
    return -1;
}

static void steer(u8 i, s8 t, s8 turn)
{
    s16 tx = (s16)((tgt_x0[(u8)t] + tgt_x1[(u8)t]) >> 1);
    s16 ty = (s16)((tgt_y0[(u8)t] + tgt_y1[(u8)t]) >> 1);
    u8 want = angle_to(tx - (s16)(sx[i] >> 8), ty - (s16)(sy[i] >> 8));
    s8 diff = (s8)(want - sang[i]);
    if (diff > turn)
        diff = turn;
    else if (diff < -turn)
        diff = (s8)-turn;
    sang[i] = (u8)(sang[i] + diff);
}

static void kill(u8 i)
{
    skind[i] = SK_NONE;
}

void shots_update(void)
{
    for (u8 i = 0; i < SH_N; i++) {
        u8 k = skind[i];
        if (k == SK_NONE)
            continue;
        if (k == SK_SPARK) {
            if (slife[i]-- == 0) {
                kill(i);
                continue;
            }
            spr_add(SG_SHOT, (s16)((s16)(sx[i] >> 8) + (PF_X - BS_X - 4)), (s16)((s16)(sy[i] >> 8) - (BS_Y + 4)),
                    SPRITE_SIZE(1, 1), sattr[i]);
            continue;
        }
        if (k == SK_SPREAD && --slife[i] == 0) {
            kill(i);
            continue;
        }
        if (k == SK_MISSILE) {
            if (--slife[i] == 0) {
                kill(i);
                continue;
            }
            /* Its own target first; if that is gone, whatever is nearest. */
            s8 t = find_ref(sref[i]);
            if (t < 0)
                t = tgt_nearest((u8)(sx[i] >> 8), (u8)(sy[i] >> 8));
            if (t >= 0)
                steer(i, t, 18);
            if (sspeed[i] < 96)
                sspeed[i] += 4;
            set_velocity(i);
            sattr[i] = TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE,
                                      VT_MISSILE + (((u8)(sang[i] + 16) >> 5) & 7) * MISSILE_FT);
        }
        if (k == SK_HOMING) {
            if (--slife[i] == 0) {
                kill(i);
                continue;
            }
            /* Steer toward the nearest target every other frame. */
            if ((i ^ frame_count) & 1) {
                s8 t = tgt_nearest((u8)(sx[i] >> 8), (u8)(sy[i] >> 8));
                if (t >= 0) {
                    steer(i, t, 14);
                    set_velocity(i);
                }
            }
        }
        sx[i] += (u16)svx[i];
        sy[i] += (u16)svy[i];
        u8 x = (u8)(sx[i] >> 8);
        u8 y = (u8)(sy[i] >> 8);
        if (x < 20 || x > 236 || y < 4 || y > 250) {
            kill(i);
            continue;
        }
        /* Towers stop shots; homing missiles fly over them. */
        if (bg_hazard && k != SK_MISSILE && bg_sky_hit_bs(x, y)) {
            fx_spark(x, y);
            kill(i);
            continue;
        }
        /* The vulcan's bolt is 16 tall: its bottom too. MGF tested it as a
         * second pass when the top missed; a box both points are in is
         * the same box either way, but one that only the bottom is in can
         * now come before another that the top is in, which only matters
         * for overlapping boxes. */
        s8 t = k == SK_VULCAN ? tgt_hit2(x, y, (u8)(y + 8)) : tgt_hit(x, y);
        if (t >= 0) {
            hit_weapon = sweap[i];
            tgt_damage((u8)t, sdmg[i]);
            fx_spark(x, y);
            kill(i);
            continue;
        }
        if (k == SK_VULCAN)
            spr_add(SG_SHOT, (s16)((s16)x + (PF_X - BS_X - 4)), (s16)((s16)y - BS_Y), SPRITE_SIZE(1, 2), sattr[i]);
        else
            spr_add(SG_SHOT, (s16)((s16)x + (PF_X - BS_X - 4)), (s16)((s16)y - (BS_Y + 4)), SPRITE_SIZE(1, 1),
                    sattr[i]);
    }
}
