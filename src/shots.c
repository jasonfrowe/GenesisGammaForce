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

/* One array of structs, as bullets.c: the 68000 walks it with a pointer. */
typedef struct
{
    u16 x, y; /* bullet space 8.8 */
    s16 vx, vy;
    u16 attr; /* the sprite's tile and flip (MGF set it at launch) */
    u8 kind, life, ang, speed, ref;
    u8 weap, dmg; /* the weapon that fired it, to credit its kills, and its damage */
} shot_t;
static shot_t shots[SH_N];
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
        shots[i].kind = SK_NONE;
}

/* A free slot, or NULL. */
static shot_t *alloc(void)
{
    for (u8 n = 0; n < SH_N; n++) {
        shot_t *s = &shots[snext];
        snext = (u8)(snext + 1 == SH_N ? 0 : snext + 1);
        if (s->kind == SK_NONE)
            return s;
    }
    return NULL;
}

u8 shots_count(u8 kind)
{
    u8 n = 0;
    for (u8 i = 0; i < SH_N; i++)
        if (shots[i].kind == kind)
            n++;
    return n;
}

static void set_velocity(shot_t *s)
{
    s->vx = vel88(COS8(s->ang), s->speed);
    s->vy = vel88(SIN8(s->ang), s->speed);
}

/* Spread orbs fade after this many frames, about 175 pixels, which keeps a
 * levelled-up Spread within the shot slots. */
#define SPREAD_LIFE 32

void shot_fire(u8 kind, u8 bx, u8 by, u8 angle, u8 speed)
{
    shot_t *s = alloc();
    if (!s)
        return;
    s->kind = kind;
    s->weap = pl_weapon;
    s->dmg = kind_dmg[kind];
    if (kind == SK_SPREAD && wp_level[WP_SPREAD] >= 3)
        s->dmg = 2; /* from LV4 orbs hit harder instead of coming faster */
    s->x = (u16)bx << 8;
    s->y = (u16)by << 8;
    s->ang = angle;
    s->speed = speed;
    s->life = kind == SK_HOMING ? 90 : kind == SK_SPREAD ? SPREAD_LIFE : 255;
    set_velocity(s);
    switch (kind) {
    case SK_VULCAN:
        s->attr = TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE, VT_VULCAN);
        break;
    case SK_SPREAD:
        s->attr = SHOT8_ATTR(SHOT8_SPREAD);
        break;
    case SK_HOMING:
        s->attr = SHOT8_ATTR(SHOT8_HOMING);
        break;
    case SK_BACK:
        s->attr = SHOT8_ATTR(SHOT8_BACK);
        break;
    }
}

void shot_spark(u8 bx, u8 by)
{
    shot_t *s = alloc();
    if (!s)
        return;
    s->kind = SK_SPARK;
    s->life = 1;
    s->x = (u16)bx << 8;
    s->y = (u16)by << 8;
    s->vx = s->vy = 0;
    s->attr = (u16)(SHOT8_ATTR(SHOT8_SPARK + (rng8() & 1)) | ((rng8() & 1) ? TILE_ATTR_HFLIP_MASK : 0));
}

void shot_missile(u8 bx, u8 by, u8 angle, u8 ref)
{
    shot_t *s = alloc();
    if (!s)
        return;
    s->kind = SK_MISSILE;
    s->weap = WP_MISSILE;
    s->dmg = kind_dmg[SK_MISSILE];
    s->x = (u16)bx << 8;
    s->y = (u16)by << 8;
    s->ang = angle;
    s->speed = 24; /* launches slow, then accelerates */
    s->life = 120;
    s->ref = ref;
    set_velocity(s);
    s->attr = TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE, VT_MISSILE);
}

/* Index of the target box belonging to ref this frame, or -1. */
static s8 find_ref(u8 ref)
{
    for (u8 t = 0; t < tgt_n; t++)
        if (tgt_ref[t] == ref)
            return (s8)t;
    return -1;
}

static void steer(shot_t *s, s8 t, s8 turn)
{
    s16 tx = (s16)((tgt_x0[(u8)t] + tgt_x1[(u8)t]) >> 1);
    s16 ty = (s16)((tgt_y0[(u8)t] + tgt_y1[(u8)t]) >> 1);
    u8 want = angle_to(tx - (s16)(s->x >> 8), ty - (s16)(s->y >> 8));
    s8 diff = (s8)(want - s->ang);
    if (diff > turn)
        diff = turn;
    else if (diff < -turn)
        diff = (s8)-turn;
    s->ang = (u8)(s->ang + diff);
}

static void kill(shot_t *s)
{
    s->kind = SK_NONE;
}

/* A shot's sprite, its middle at x and its top at y in bullet space, with
 * the VDP's 128 on each axis; returns where the next goes. */
static inline VDPSprite *put(VDPSprite *e, u8 x, s16 y, u8 size, u16 attr)
{
    e->y = (s16)(y + (128 - BS_Y));
    e->size = size;
    e->attribut = attr;
    e->x = (s16)((s16)x + (128 + PF_X - BS_X - 4));
    return e + 1;
}

void shots_update(void)
{
    VDPSprite *e = spr_open(SG_SHOT), *end = spr_room_end(SG_SHOT);
    shot_t *s = shots;
    for (u8 i = 0; i < SH_N; i++, s++) {
        u8 k = s->kind;
        if (k == SK_NONE)
            continue;
        if (k == SK_SPARK) {
            if (s->life-- == 0) {
                kill(s);
                continue;
            }
            if (e < end)
                e = put(e, (u8)(s->x >> 8), (s16)((s16)(s->y >> 8) - 4), SPRITE_SIZE(1, 1), s->attr);
            continue;
        }
        if (k == SK_SPREAD && --s->life == 0) {
            kill(s);
            continue;
        }
        if (k == SK_MISSILE) {
            if (--s->life == 0) {
                kill(s);
                continue;
            }
            /* Its own target first; if that is gone, whatever is nearest. */
            s8 t = find_ref(s->ref);
            if (t < 0)
                t = tgt_nearest((u8)(s->x >> 8), (u8)(s->y >> 8));
            if (t >= 0)
                steer(s, t, 18);
            if (s->speed < 96)
                s->speed += 4;
            set_velocity(s);
            s->attr = TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE,
                                      VT_MISSILE + (((u8)(s->ang + 16) >> 5) & 7) * MISSILE_FT);
        }
        if (k == SK_HOMING) {
            if (--s->life == 0) {
                kill(s);
                continue;
            }
            /* Steer toward the nearest target every other frame. */
            if ((i ^ frame_count) & 1) {
                s8 t = tgt_nearest((u8)(s->x >> 8), (u8)(s->y >> 8));
                if (t >= 0) {
                    steer(s, t, 14);
                    set_velocity(s);
                }
            }
        }
        s->x += (u16)s->vx;
        s->y += (u16)s->vy;
        u8 x = (u8)(s->x >> 8);
        u8 y = (u8)(s->y >> 8);
        if (x < 20 || x > 236 || y < 4 || y > 250) {
            kill(s);
            continue;
        }
        /* Towers stop shots; homing missiles fly over them. */
        if (bg_hazard && k != SK_MISSILE && bg_sky_hit_bs(x, y)) {
            fx_spark(x, y);
            kill(s);
            continue;
        }
        /* The vulcan's bolt is 16 tall: its bottom too. MGF tested it as a
         * second pass when the top missed; a box both points are in is
         * the same box either way, but one that only the bottom is in can
         * now come before another that the top is in, which only matters
         * for overlapping boxes. */
        s8 t = k == SK_VULCAN ? tgt_hit2(x, y, (u8)(y + 8)) : tgt_hit(x, y);
        if (t >= 0) {
            hit_weapon = s->weap;
            tgt_damage((u8)t, s->dmg);
            fx_spark(x, y);
            kill(s);
            continue;
        }
        if (e == end)
            spr_dropped++;
        else if (k == SK_VULCAN)
            e = put(e, x, y, SPRITE_SIZE(1, 2), s->attr);
        else
            e = put(e, x, (s16)((s16)y - 4), SPRITE_SIZE(1, 1), s->attr);
    }
    spr_close(SG_SHOT, e);
}
