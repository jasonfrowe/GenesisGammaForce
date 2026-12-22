#include "bg.h"
#include "bullets.h"
#include "fx.h"
#include "game.h"
#include "hud.h"
#include "input.h"
#include "player.h"
#include "score.h"
#include "sfx.h"
#include "shots.h"
#include "sprites.h"
#include "targets.h"
#include "util.h"
#include "overlay.h"
#include "vram.h"
#include "weather.h"

s16 pl_x, pl_y;
u8 pl_bx, pl_by;
u8 pl_state;
u8 pl_lives;
u8 pl_weapon;
u8 sword_gauge;
bool sword_active;
u8 sword_x0, sword_x1, sword_y0, sword_y1;
u8 hyper_timer;

static s8 bank;
static u8 invuln;
static u8 dead_timer;
static u8 fire_cd;
static u8 sword_tick;
static u8 shown_weapon = 0xFF, shown_gauge = 0xFF, shown_lives = 0xFF, shown_level = 0xFF;
static u8 extend_timer, level_timer;
static bool armor, painted; /* TEDDY BEAR's; and whether the art in VRAM is blue */

u8 wp_level[10];
u8 hit_weapon;
static u16 wp_xp[10];
/* Experience to reach each level. */
static const u16 level_xp[WP_LEVELS] = {0, 100, 300};
#define LEVEL_ROW 19

/* A firing interval at the current weapon's level: x1 down to x3/4. */
static u8 cd(u8 w, u8 base)
{
    return (u8)((base * (8 - wp_level[w]) + 7) >> 3);
}

#define LIVES_MAX 7 /* as many as the HUD shows */
#define EXTEND_ROW 18

/*
 * Homing missiles: while the button is held, a lock-on ring grows out from
 * the ship. Each target it sweeps over is locked, marked with a reticle,
 * and LOCK_DELAY frames later gets a missile of its own. After a full sweep
 * the ring starts again with fresh locks. MGF's ring took half a
 * second to reach 96 pixels, and a missile waited 12 frames more. This one
 * is out in 9 and launches at once, but it stops at 80 (further, it was too
 * strong), locks fewer targets a sweep (lock_most) and its missiles hit less
 * hard (shots.c).
 */
#define SPR_LOCK_RING 8 /* MGF's lock-on sprites: ring dots, then reticles */
#define LOCK_N 6
#define LOCK_DELAY 5 /* less 1 a level */
#define RING_MIN 10
#define RING_MAX 80
#define RING_GROW 8  /* pixels a frame, plus 1 a level */
#define RING_REST 24 /* frames at full size before the next sweep, less 4 a level */
static const u8 lock_most[WP_LEVELS] = {2, 3, 4}; /* targets a sweep */
static u8 ring_r, ring_rest;
static u8 lock_n;
static u8 lock_ref[LOCK_N], lock_timer[LOCK_N]; /* timer 0 = missile away */
static u8 lock_side;

static void lock_reset(void)
{
    ring_r = 0;
    ring_rest = 0;
    lock_n = 0;
}

static bool locked(u8 ref)
{
    for (u8 k = 0; k < lock_n; k++)
        if (lock_ref[k] == ref)
            return TRUE;
    return FALSE;
}

/* The ring: dots turning around the ship; and reticles on the locked
 * targets that are still there. MGF kept these sprites up between frames;
 * the list here is rebuilt every frame, so player_update() draws them. */
static void lock_draw(void)
{
    if (!ring_r && !lock_n)
        return;
    s16 sx = PF_X + (pl_bx - BS_X), sy = pl_by - BS_Y;
    u8 spin = (u8)(frame_count << 1);
    u16 dot = TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE, VT_SHOT8 + 3); /* MGF's SHOT8_HOMING + 1 */
    for (u8 k = 0; k < SPR_LOCK_RING; k++) {
        u8 a = (u8)(spin + k * 32);
        s16 x = (s16)(sx + (((s16)COS8(a) * ring_r) >> 7) - 4);
        if (x <= PF_X - 8 || x >= PF_X + PF_W)
            continue; /* behind a panel */
        spr_add(SG_PLAYER, x, (s16)(sy + (((s16)SIN8(a) * ring_r) >> 7) - 4),
                SPRITE_SIZE(1, 1), dot);
    }
    u16 ret = TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE, VT_LOCK + ((frame_count >> 2) & 1) * LOCK_FT);
    for (u8 k = 0; k < lock_n; k++) {
        s8 t = -1;
        for (u8 i = 0; i < tgt_n; i++)
            if (tgt[i].ref == lock_ref[k])
                t = (s8)i;
        if (t < 0)
            continue;
        u8 cx = tgt[(u8)t].mx;
        u8 cy = tgt[(u8)t].my;
        spr_add(SG_PLAYER, (s16)((s16)cx + (PF_X - BS_X - 8)), (s16)((s16)cy - (BS_Y + 8)), SPRITE_SIZE(2, 2), ret);
    }
}

static void missiles(void)
{
    /* Sweep the ring out, then rest, then start a new sweep. */
    if (ring_r == 0) {
        ring_r = RING_MIN;
        lock_n = 0;
    } else if (ring_r < RING_MAX) {
        ring_r += (u8)(RING_GROW + wp_level[WP_MISSILE]);
    } else if (++ring_rest >= RING_REST - 4 * wp_level[WP_MISSILE]) {
        ring_rest = 0;
        ring_r = RING_MIN;
        lock_n = 0;
    }

    /* Lock anything inside the ring. Distance is max + min/2, near enough a circle. */
    for (u8 i = 0; i < tgt_n && lock_n < lock_most[wp_level[WP_MISSILE]]; i++) {
        u8 cx = tgt[i].mx;
        u8 cy = tgt[i].my;
        u8 ax = absdiff8(cx, pl_bx), ay = absdiff8(cy, pl_by);
        u16 d = ax > ay ? (u16)ax + (ay >> 1) : (u16)ay + (ax >> 1);
        if (d <= ring_r && !tgt[i].shut && !locked(tgt[i].ref)) {
            lock_ref[lock_n] = tgt[i].ref;
            lock_timer[lock_n] = (u8)(LOCK_DELAY - wp_level[WP_MISSILE]);
            lock_n++;
            sfx_player(SFX_LOCK, SFX_PRI_FIRE);
        }
    }

    /* Count down each lock, then launch, alternating sides. */
    for (u8 k = 0; k < lock_n; k++) {
        if (lock_timer[k] && --lock_timer[k] == 0) {
            lock_side ^= 1;
            shot_missile((u8)(pl_bx + (lock_side ? 8 : -8)), pl_by, lock_side ? ANG_UP + 48 : ANG_UP - 48,
                         lock_ref[k]);
            sfx_player(SFX_HOMING, SFX_PRI_FIRE);
        }
    }
}

#define X_MIN Q4(10)
#define X_MAX Q4(PF_W - 10)
#define Y_MIN Q4(16)
#define Y_MAX Q4(PF_H - 14)

/* Nothing stays drawn here between frames: hiding is forgetting the lock. */
void player_hide(void)
{
    lock_reset();
}

/* The ship's art in VRAM: its own, or blue while it has armour. */
static void paint(bool blue)
{
    if (blue == painted)
        return;
    painted = blue;
    VDP_loadTileData(blue ? spr_player_blue : spr_player, VT_PLAYER, PLAYER_FRAMES * PLAYER_FT, DMA_QUEUE);
}

void player_unpaint(void)
{
    paint(FALSE);
}

void player_respawn(void)
{
    armor = difficulty == DIFF_TEDDY;
    paint(armor);
    pl_x = Q4(PF_W / 2);
    pl_y = Q4(PF_H - 30);
    pl_state = PL_ALIVE;
    invuln = 120;
    bank = 0;
    fire_cd = 0;
    sword_active = FALSE;
}

/* Test hook: 1 to WP_LEVELS holds every weapon at that level (poke it before Start). */
volatile u8 test_level;

void player_reset(void)
{
    pl_lives = difficulty == DIFF_TEDDY ? 5 : 3;
    sword_gauge = 0;
    hyper_timer = 0;
    pl_weapon = WP_VULCAN;
    for (u8 w = 0; w < 10; w++) {
        wp_level[w] = test_level ? (u8)(test_level - 1) : 0;
        wp_xp[w] = 0;
    }
    level_timer = 0;
    shown_weapon = shown_gauge = shown_lives = shown_level = 0xFF;
    extend_timer = 0;
    player_respawn();
    invuln = 0;
}

/* Test hook: a play script pokes 1 to make the ship invulnerable. */
volatile u8 test_god;

bool player_vulnerable(void)
{
    return pl_state == PL_ALIVE && invuln == 0 && hyper_timer == 0 && !test_god;
}

void player_hit(void)
{
    if (!player_vulnerable())
        return;
    if (armor) {
        /* The armour takes it: a second and a half to get clear. */
        armor = FALSE;
        paint(FALSE);
        invuln = 90;
        fx_explode(pl_x >> 4, pl_y >> 4, 0);
        sfx_player(SFX_BOSS_HIT, SFX_PRI_TOP);
        return;
    }
    fx_explode(pl_x >> 4, pl_y >> 4, 1);
    fx_explode((pl_x >> 4) - 6, (pl_y >> 4) + 4, 0);
    fx_explode((pl_x >> 4) + 6, (pl_y >> 4) - 4, 0);
    sfx_player(SFX_PLAYER_DIE, SFX_PRI_TOP);
    pl_state = PL_DEAD;
    dead_timer = 90;
    if (pl_lives)
        pl_lives--;
    sword_active = FALSE;
    sword_gauge = 0; /* dying loses the Hyper Sword charge */
    chain_break();   /* and the chain */
    player_hide();
}

void sword_absorb(void)
{
    if (sword_gauge < SWORD_GAUGE_MAX)
        sword_gauge++;
    score_add(10);
}

/* Damage every target overlapping the sword box. */
static void sword_strike(u8 dmg)
{
    hit_weapon = hyper_timer ? WP_HYPER : WP_SWORD;
    for (u8 i = 0; i < tgt_n; i++) {
        if (tgt[i].x1 > sword_x0 && tgt[i].x0 < sword_x1 && tgt[i].y1 > sword_y0 && tgt[i].y0 < sword_y1)
            tgt_damage(i, dmg);
    }
}

static void fire(u8 w)
{
    if (w != WP_MISSILE && (ring_r || lock_n))
        lock_reset(); /* letting go cancels the sweep and any pending locks */
    u8 nx = pl_bx, ny = (u8)(pl_by - 10);
    if (fire_cd)
        fire_cd--;

    switch (w) {
    case WP_VULCAN:
        if (fire_cd == 0 && shots_count(SK_VULCAN) < 8 + 2 * wp_level[w]) {
            shot_fire(SK_VULCAN, nx, (u8)(ny - 4), ANG_UP, 128);
            /* It is the strongest gun as it is: every 4 frames, and from LV2
             * one bolt in four comes a frame sooner, at LV3 one in two. */
            static const u8 sooner[WP_LEVELS] = {0, 1, 2};
            static u8 bolt;
            fire_cd = (++bolt & 3) < sooner[wp_level[w]] ? 3 : 4;
            sfx_player(SFX_VULCAN, SFX_PRI_FIRE);
        }
        break;
    case WP_MISSILE:
        missiles();
        break;
    case WP_HOMING:
        if (fire_cd == 0 && shots_count(SK_HOMING) < 8 + 2 * wp_level[w]) {
            /* One dart every 8 frames, alternating sides: 7.5 damage/s at LV1. */
            static bool side;
            side = !side;
            if (side)
                shot_fire(SK_HOMING, (u8)(pl_bx - 10), pl_by, ANG_UP - 40, 60);
            else
                shot_fire(SK_HOMING, (u8)(pl_bx + 10), pl_by, ANG_UP + 40, 60);
            fire_cd = cd(w, 8);
            sfx_player(SFX_HOMING, SFX_PRI_FIRE);
        }
        break;
    case WP_SPREAD:
        if (fire_cd == 0) {
            /* Five orbs; seven at LV3, at LV2's rate. */
            static const u8 spread_cd[WP_LEVELS] = {10, 9, 9};
            s8 step = wp_level[w] >= 2 ? 8 : 12;
            for (s8 a = -24; a <= 24; a += step)
                shot_fire(SK_SPREAD, nx, ny, (u8)(ANG_UP + a), 88);
            fire_cd = spread_cd[wp_level[w]];
            sfx_player(SFX_SPREAD, SFX_PRI_FIRE);
        }
        break;
    case WP_WIDE:
        if (fire_cd == 0) {
            shot_fire(SK_VULCAN, nx, (u8)(ny - 4), ANG_UP, 128);
            shot_fire(SK_BACK, (u8)(pl_bx - 6), pl_by, ANG_DOWN + 36, 80);
            shot_fire(SK_BACK, (u8)(pl_bx + 6), pl_by, ANG_DOWN - 36, 80);
            shot_fire(SK_BACK, (u8)(pl_bx - 8), pl_by, 128 + 12, 80);
            shot_fire(SK_BACK, (u8)(pl_bx + 8), pl_by, (u8)(0 - 12), 80);
            fire_cd = cd(w, 8);
            sfx_player(SFX_SPREAD, SFX_PRI_FIRE);
        }
        break;
    case WP_PLASMA: {
        /* A crackling link to the nearest target in front of the ship. */
        s8 t = tgt_nearest(nx, ny);
        if (t >= 0 && tgt[(u8)t].y1 < pl_by) {
            u8 tx = tgt[(u8)t].mx;
            u8 ty = tgt[(u8)t].my;
            s16 dx = (s16)tx - nx, dy = (s16)ty - ny;
            for (u8 k = 1; k <= 5; k++) {
                s16 f = (s16)(k * 13); /* k/5 in 64ths */
                u8 jx = (u8)((rng8() & 7) - 3);
                shot_spark((u8)(nx + ((dx * f) >> 6) + (s8)jx), (u8)(ny + ((dy * f) >> 6)));
            }
            /* Weakest weapon: it locks on by itself, 1 every 8 frames = 7.5/s at LV1. */
            if (fire_cd == 0) {
                hit_weapon = WP_PLASMA;
                tgt_damage((u8)t, 1);
                fire_cd = cd(w, 8);
                sfx_player(SFX_PLASMA, SFX_PRI_FIRE);
            }
        } else {
            for (u8 k = 1; k <= 3; k++)
                shot_spark((u8)(nx + (rng8() & 3) - 1), (u8)(ny - k * 9));
        }
        break;
    }
    default:
        break;
    }
}

static void update_sword(u8 w, s16 sx, s16 sy)
{
    bool hyper = hyper_timer != 0;
    sword_active = hyper || w == WP_SWORD;
    if (!hyper)
        ov_release(OV_HYPER);
    if (!sword_active)
        return;
    sword_tick++;
    u8 f = (u8)((sword_tick >> 2) & 3);
    if (hyper) {
        /* Doubled: 96 x 64 of blade, and the beam above it, from the overlay.
         * MGF flashed it with its all-white FLASH palette; PAL1 here. */
        u16 vt_sword, vt_beam;
        bool shown = ov_hyper(f, (u8)((sword_tick >> 2) & 1), &vt_sword, &vt_beam);
        if (shown)
            spr_put(SG_PLAYER, (s16)(sx - 48), (s16)(sy - 70), &lay_96x64,
                    TILE_ATTR_FULL((sword_tick & 4) ? PAL_FIRE : PAL_ENEMY, FALSE, FALSE, FALSE, vt_sword), FALSE);
        sword_x0 = pl_bx > 48 ? (u8)(pl_bx - 48) : 0;
        sword_x1 = pl_bx < 207 ? (u8)(pl_bx + 48) : 255;
        sword_y0 = pl_by > 72 ? (u8)(pl_by - 72) : 0;
        sword_y1 = (u8)(pl_by - 4);
        if ((sword_tick & 3) == 0)
            sword_strike(3); /* 45/s */
        /* The blade's energy also lances up the screen as a beam. */
        s16 top = sy - 16 - 128;
        if (shown)
            for (u8 k = 0; k < 3; k++)
                spr_put(SG_PLAYER, (s16)(sx - 16), (s16)(top - 128 * k), &lay_32x128,
                        TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE, vt_beam), FALSE);
        if ((sword_tick & 3) == 2) { /* beam 2 every 4 frames, 30/s */
            u8 x0 = (u8)(pl_bx - 14), x1 = (u8)(pl_bx + 14);
            hit_weapon = WP_HYPER;
            for (u8 i = 0; i < tgt_n; i++)
                if (tgt[i].x1 > x0 && tgt[i].x0 < x1 && tgt[i].y0 < pl_by)
                    tgt_damage(i, 2);
        }
    } else {
        spr_put(SG_PLAYER, (s16)(sx - 24), (s16)(sy - 34), &lay_48x32,
                TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE, VT_SWORD + f * SWORD_FT), FALSE);
        sword_x0 = pl_bx > 24 ? (u8)(pl_bx - 24) : 0;
        sword_x1 = pl_bx < 231 ? (u8)(pl_bx + 24) : 255;
        sword_y0 = pl_by > 36 ? (u8)(pl_by - 36) : 0;
        sword_y1 = (u8)(pl_by - 4);
        /* 3 every 8 frames = 22/s at LV1, 30/s, then 4 every 5 = 48/s: it has
         * to get close. It also absorbs pink bullets. fire() counts fire_cd down. */
        if (fire_cd == 0) {
            static const u8 sword_dmg[WP_LEVELS] = {3, 3, 4}, sword_cd[WP_LEVELS] = {8, 6, 5};
            sword_strike(sword_dmg[wp_level[WP_SWORD]]);
            fire_cd = sword_cd[wp_level[WP_SWORD]];
        }
        if ((sword_tick & 15) == 0)
            sfx_player(SFX_SWORD, SFX_PRI_FIRE);
    }
}

void weapon_xp(u8 xp)
{
    u8 w = hit_weapon;
    if (w == WP_NONE || w >= WP_HYPER || w == WP_ALL || test_level)
        return;
    u8 lv = wp_level[w];
    if (lv >= WP_LEVELS - 1)
        return;
    if (w == WP_VULCAN)
        xp = (u8)((xp + 1) >> 1); /* the strongest gun learns slowest */
    wp_xp[w] += xp; /* stops at the top level, well short of overflowing */
    if (wp_xp[w] >= level_xp[lv + 1]) {
        wp_level[w] = ++lv;
        /* "SPREAD LV3" in the playfield for a moment. */
        char msg[] = "LEVEL UP! LV ";
        msg[12] = (char)('1' + lv);
        hud_clear_row(LEVEL_ROW);
        hud_center(LEVEL_ROW, msg, HC_GREEN);
        level_timer = 90;
        sfx_player(SFX_LEVELUP, SFX_PRI_EVENT);
    }
}

/* Extra lives from the score: at 50,000, 100,000, then every 100,000 (score.c). */
static void extends(void)
{
    if (extend_timer && --extend_timer == 0)
        hud_clear_row(EXTEND_ROW);
    if (level_timer && --level_timer == 0)
        hud_clear_row(LEVEL_ROW);
    if (!score_extends || (pl_state == PL_DEAD && pl_lives == 0))
        return;
    score_extends--;
    if (pl_lives < LIVES_MAX)
        pl_lives++;
    hud_clear_row(EXTEND_ROW);
    hud_text(16, EXTEND_ROW, "EXTEND!", HC_YELLOW, HC_CLEAR);
    extend_timer = 120;
    sfx_player(SFX_EXTEND, SFX_PRI_TOP);
}

/* The ship and its flames at screen (sx, sy), its top left. */
static void player_draw(s16 sx, s16 sy)
{
    bool blink = invuln && (invuln & 4);
    if (blink)
        return;
    u8 ab = (u8)(bank < 0 ? -bank : bank);
    u8 f = ab < 4 ? 0 : (ab < 9 ? 1 : 2);
    bool flip = bank < 0;
    /* MGF flashed the ship white (its FLASH palette) in the hyper sword's glow. */
    u8 pal = hyper_timer && (frame_count & 2) ? PAL_ENEMY : PAL_FIRE;
    spr_add(SG_PLAYER, sx, sy, SPRITE_SIZE(3, 3), TILE_ATTR_FULL(pal, FALSE, FALSE, flip, VT_PLAYER + f * PLAYER_FT));

    static const s8 flame_l[3] = {4, 5, 6}, flame_r[3] = {11, 10, 9};
    u8 ff = (u8)((frame_count >> 1) & 3);
    for (u8 k = 0; k < 2; k++) {
        s16 x = sx + (k ? flame_r[f] : flame_l[f]);
        if (flip) /* mirrored frames: swap the flame offsets */
            x = sx + 23 - 7 - (k ? flame_l[f] : flame_r[f]);
        spr_add(SG_PLAYER, x, (s16)(sy + 21), SPRITE_SIZE(1, 1),
                TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE, VT_FLAME + ((ff + k * 2) & 3) * FLAME_FT));
    }
}

void player_update(bool controls)
{
    extends();
    if (pl_state == PL_DEAD) {
        if (dead_timer && --dead_timer == 0 && pl_lives)
            player_respawn();
        return;
    }

    u16 held = controls ? in_held : 0;
    u16 pressed = controls ? in_pressed : 0;
    u8 w = (u8)((held >> 4) & 7);
    if (w == WP_ALL)
        w = WP_VULCAN;
    if (held & IN_SWORD)
        w = WP_SWORD;

    /* Hyper sword: its own button, and only with a full gauge. Holding the
     * sword while the gauge fills never sets it off. */
    if ((pressed & IN_HYPER) && sword_gauge >= SWORD_GAUGE_MAX && hyper_timer == 0) {
        hyper_timer = 150;
        sword_gauge = 0;
        u8 n = bullets_cancel_all();
        score_add((u16)n * 20);
        sfx_player(SFX_HYPER, SFX_PRI_TOP);
    }
    if (hyper_timer)
        hyper_timer--;

    /* Movement: slower while firing, slower still with the sword out. */
    s16 sp = w ? (sword_active ? 18 : 24) : 32;
    s16 dx = 0, dy = 0;
    if (held & IN_LEFT)
        dx = -sp;
    if (held & IN_RIGHT)
        dx = sp;
    if (held & IN_UP)
        dy = -sp;
    if (held & IN_DOWN)
        dy = sp;
    if (dx && dy) {
        dx = (s16)((dx * 3) >> 2);
        dy = (s16)((dy * 3) >> 2);
    }
    pl_x += dx;
    if (controls)
        pl_x -= weather_wind; /* a blizzard's; the ship does not bank for it */
    pl_y += dy;
    if (pl_x < X_MIN)
        pl_x = X_MIN;
    if (pl_x > X_MAX)
        pl_x = X_MAX;
    if (pl_y < Y_MIN)
        pl_y = Y_MIN;
    if (pl_y > Y_MAX)
        pl_y = Y_MAX;

    if (dx < 0 && bank > -10)
        bank--;
    else if (dx > 0 && bank < 10)
        bank++;
    else if (dx == 0 && bank)
        bank += bank > 0 ? -1 : 1;

    s16 gx = pl_x >> 4, gy = pl_y >> 4;
    pl_bx = (u8)(gx + BS_X);
    pl_by = (u8)(gy + BS_Y);

    /* Flying into a tower is fatal, and so is an erupting flare. */
    if (bg_sky_hit_fine(gx, gy) || bg_flare_hit(gx, gy) || bg_flare_hit(gx - 4, gy) || bg_flare_hit(gx + 4, gy)) {
        player_hit();
        if (pl_state != PL_ALIVE)
            return;
    }
    if (invuln)
        invuln--;

    if (w)
        pl_weapon = w;
    fire(w);

    /* Sprites: the sword over the ship, as MGF's list had them. */
    s16 sx = PF_X + gx - 12, sy = gy - 12;
    lock_draw();
    update_sword(w, sx + 12, sy + 12);
    player_draw(sx, sy);
}

static const char *const weapon_name[10][2] = {
    {"", ""},
    {"VULCAN", ""},
    {"HOMING", ""},
    {"HOMING", "PLASMA"},
    {"SPREAD", ""},
    {"WIDE", "SHOT"},
    {"HOMING", "MISSILE"},
    {"VULCAN", ""},
    {"RADIANT", "SWORD"},
    {"HYPER", "SWORD"},
};

void player_hud(bool force)
{
    u8 w = hyper_timer ? WP_HYPER : pl_weapon;
    /*
     * Right panel, top: the weapon's icon with its level and progress
     * beside it, and its name below.
     *   rows 2-3  [icon] LV3 / progress bar
     *   rows 4-5  name
     */
    if (w != shown_weapon || force) {
        shown_weapon = w;
        hud_gfx(33, 2, VT_ICONS + w * ICONS_FT, 2, 2, PAL_FIRE);
        hud_fill(33, 4, 7, ' ', HC_WHITE, HC_PANEL);
        hud_fill(33, 5, 7, ' ', HC_WHITE, HC_PANEL);
        hud_text(33, 4, weapon_name[w][0], HC_WHITE, HC_PANEL);
        hud_text(33, 5, weapon_name[w][1], HC_WHITE, HC_PANEL);
    }
    /* The weapon's level, and its progress to the next one. */
    u8 lw = w == WP_ALL ? WP_VULCAN : w;
    u8 shown = 0xFE;
    u8 halves = 0;
    if (lw && lw < WP_HYPER) {
        u8 lv = wp_level[lw];
        if (lv < WP_LEVELS - 1) {
            u16 lo = level_xp[lv], hi = level_xp[lv + 1];
            halves = (u8)((u16)(wp_xp[lw] - lo) * 8 / (hi - lo));
        }
        /* Three levels don't fit in one bit: weapon, level and bar, each its own number. */
        shown = (u8)((lw * WP_LEVELS + lv) * 8 + halves);
    }
    if (shown != shown_level || force) {
        shown_level = shown;
        hud_fill(35, 2, 5, ' ', HC_WHITE, HC_PANEL);
        hud_fill(35, 3, 5, ' ', HC_WHITE, HC_PANEL);
        if (shown != 0xFE) {
            u8 lv = wp_level[lw];
            char t[] = "LV1";
            t[2] = (char)('1' + lv);
            hud_text(36, 2, t, lv ? HC_GREEN : HC_GRAY, HC_PANEL);
            if (lv >= WP_LEVELS - 1)
                hud_text(36, 3, "MAX", HC_YELLOW, HC_PANEL);
            else
                hud_bar(36, 3, 4, halves, HC_GREEN);
        }
    }
    u8 g = sword_gauge;
    if (g != shown_gauge || force) {
        shown_gauge = g;
        u8 halves = (u8)((u16)g * 14 / SWORD_GAUGE_MAX);
        hud_bar(33, 7, 7, halves, g >= SWORD_GAUGE_MAX ? ((frame_count & 8) ? HC_WHITE : HC_CYAN) : HC_VIOLET);
        /* Full: a pulsing Hyper Sword sign and READY. */
        if (g >= SWORD_GAUGE_MAX) {
            bool hi = frame_count & 8;
            /* MGF flashed the sign white (FLASH); PAL1 here. */
            hud_gfx(33, 8, VT_ICONS + WP_HYPER * ICONS_FT, 2, 2, hi ? PAL_ENEMY : PAL_FIRE);
            hud_text(35, 8, "READY", hi ? HC_WHITE : HC_YELLOW, HC_PANEL);
        } else {
            hud_blank(33, 8, 7, 2);
        }
    }
    if (g >= SWORD_GAUGE_MAX && (frame_count & 7) == 0)
        shown_gauge = 0xFF; /* keep the full gauge flashing */
    /* Lives: "03 x" and a mini ship. */
    if (pl_lives != shown_lives || force) {
        shown_lives = pl_lives;
        char t[] = "00 x";
        t[0] = (char)('0' + pl_lives / 10);
        t[1] = (char)('0' + pl_lives % 10);
        hud_text(33, 12, t, pl_lives ? HC_WHITE : HC_RED, HC_PANEL);
        /* MGF's sat at (298, 92), between cells. */
        hud_gfx(37, 11, VT_MINISHIP, 2, 2, PAL_FIRE);
    }
}
