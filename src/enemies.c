#include "bg.h"
#include "bullets.h"
#include "enemies.h"
#include "fx.h"
#include "game.h"
#include "player.h"
#include "score.h"
#include "sfx.h"
#include "sprites.h"
#include "stage.h"
#include "targets.h"
#include "util.h"
#include "vram.h"

typedef struct
{
    u8 hp;
    u16 score;
    u8 hw, hh; /* hitbox half sizes */
    u8 w, h;   /* sprite size */
    u8 frames; /* frames it animates through (turrets and tanks aim instead) */
} etype_t;

/* MGF's table; the art is per stage here (en_vt). */
static const etype_t etypes[] = {
    [ET_DART] = {2, 100, 6, 6, 16, 16, 2},
    [ET_SAUCER] = {4, 200, 7, 6, 16, 16, 4},
    [ET_DRONE] = {10, 300, 7, 7, 16, 16, 2},
    [ET_GUNSHIP] = {60, 2000, 14, 13, 32, 32, 2},
    [ET_TURRET] = {8, 300, 7, 7, 16, 16, 1},
    [ET_TANK] = {10, 400, 7, 6, 16, 16, 1},
    [ET_WASP] = {3, 150, 6, 6, 16, 16, 2},
    [ET_GUNBOAT] = {24, 1200, 8, 14, 32, 32, 2},
    /* Stage 4's own art (milestone 3). */
    [ET_TRAIN] = {24, 800, 7, 14, 32, 32, 1},
};

/* Where the stage loaded each type's art in each colour, 0 if it didn't.
 * MGF kept every colour in one copy of the art and switched palettes;
 * the enemies here share PAL1, so each colour is its own copy. */
static u16 en_vt[ET_COUNT][4];
volatile u8 enemy_no_art;

u16 enemies_art_tiles(const stage_gfx_t *g)
{
    u16 n = 0;
    for (u8 k = 0; k < g->enemy_sets_n; k++) {
        const sheet_t *sh = enemy_art[g->enemy_sets[k]].sh;
        n += (u16)(sh->frames * sh->lay->tiles);
    }
    return n;
}

void enemies_load(const stage_gfx_t *g, u16 vt)
{
    memset(en_vt, 0, sizeof(en_vt));
    for (u8 k = 0; k < g->enemy_sets_n; k++) {
        const enemy_art_t *a = &enemy_art[g->enemy_sets[k]];
        u16 n = (u16)(a->sh->frames * a->sh->lay->tiles);
        VDP_loadTileData(a->sh->tiles, vt, n, DMA);
        en_vt[a->type][a->color] = vt;
        vt += n;
    }
}

static u8 e_type[EN_N], e_color[EN_N], e_hp[EN_N], e_state[EN_N], e_flash[EN_N], e_param[EN_N];
static u16 e_timer[EN_N];
static s16 e_x[EN_N], e_y[EN_N], e_vx[EN_N], e_vy[EN_N], e_base[EN_N];
static u8 e_aim[EN_N];
/* Steering round towers: sideways speed (Q4), the x it is making for (0
 * for none), and how wide it weaves, in sixteenths of its full weave. */
static s8 e_sv[EN_N];
static u8 e_tx[EN_N], e_amp[EN_N];

static u8 e_frame[EN_N]; /* the frame drawn, and the tank's mirroring */
static bool e_flip[EN_N];

void enemies_reset(void)
{
    for (u8 i = 0; i < EN_N; i++)
        e_type[i] = ET_NONE;
}

u8 enemies_alive(void)
{
    u8 n = 0;
    for (u8 i = 0; i < EN_N; i++)
        if (e_type[i] != ET_NONE)
            n++;
    return n;
}

s8 enemy_spawn(u8 type, u8 color, s16 gx, s16 gy, u8 param)
{
    /* Ground units need a plane 0 sprite, which only the low slots have. */
    bool ground = EN_GROUND(type);
    u8 last = ground ? stage->gspr_n : EN_N;
    if (!en_vt[type][color]) {
        enemy_no_art++; /* the art import and the stage's script disagree */
        return -1;
    }
    for (u8 i = 0; i < last; i++) {
        u8 j = ground ? i : (u8)(EN_N - 1 - i); /* air fills from the top */
        if (e_type[j] != ET_NONE)
            continue;
        const etype_t *t = &etypes[type];
        e_type[j] = type;
        e_color[j] = color;
        e_hp[j] = t->hp;
        e_state[j] = 0;
        e_timer[j] = 0;
        e_flash[j] = 0;
        e_param[j] = param;
        e_x[j] = Q4(gx);
        e_y[j] = Q4(gy);
        e_base[j] = Q4(gx);
        e_vx[j] = 0;
        e_vy[j] = 0;
        e_aim[j] = 0;
        e_sv[j] = 0;
        e_tx[j] = 0;
        e_amp[j] = 16;
        e_frame[j] = 0;
        e_flip[j] = FALSE;
        (void)t;
        return (s8)j;
    }
    return -1;
}

static void kill(u8 i)
{
    e_type[i] = ET_NONE;
}

static void destroy(u8 i)
{
    s16 gx = e_x[i] >> 4, gy = e_y[i] >> 4;
    const etype_t *t = &etypes[e_type[i]];
    if (e_type[i] == ET_GUNSHIP || e_type[i] == ET_GUNBOAT || e_type[i] == ET_TRAIN) {
        fx_explode(gx, gy, 1);
        fx_explode(gx - 10, gy - 8, 0);
        fx_explode(gx + 10, gy + 6, 0);
        sfx_enemy(SFX_BIG_EXPLODE, SFX_PRI_DESTROY);
    } else {
        fx_explode(gx, gy, e_type[i] == ET_DRONE);
        sfx_enemy(SFX_EXPLODE, SFX_PRI_DESTROY);
    }
    score_add(t->score);
    weapon_xp((u8)(1 + (t->hp >> 2)));
    u16 bonus = chain_kill(e_color[i]);
    if (bonus)
        stage_chain_popup(bonus);
    kill(i);
}

/*
 * Flying enemies steer around towers. The waves are laid out clear of
 * them (tools/art/airpath.py), so this is for what that cannot plan: a
 * drone or gunship holding station while the sky slides under it, a dart
 * once it has turned on the player. Every other frame each one looks at
 * the sky rows it covers and the ones it will meet next, and if a tower
 * is in its way picks the nearest place across that is clear; then it
 * banks toward it, gathering sideways speed and easing off as it arrives,
 * and weaves narrower meanwhile. Clear again, it straightens out.
 */
#define STEER_MAX 28 /* sideways speed, Q4: 1.75 px per frame */
#define STEER_ACC 3  /* and how fast that changes */
#define AMP_MIN 5

static bool weaving(u8 i)
{
    u8 t = e_type[i];
    return t == ET_SAUCER || t == ET_WASP || (t == ET_GUNSHIP && e_state[i] == 1);
}

/* The weave's half width in pixels, narrowed as it steers. */
static u8 weave_px(u8 i)
{
    u8 full = e_type[i] == ET_GUNSHIP ? 40 : e_param[i];
    return e_amp[i] == 16 ? full : (u8)((full * e_amp[i]) >> 4);
}

/* Columns (16 pixels each) that x - hw .. x + hw covers. The masks from a
 * column up, and up to one, come from tables: plan_steer() can ask 46 times
 * for one enemy, and the 68000 takes 2 cycles a bit to shift. */
static const u16 col_from[12] = {0xFFFF, 0xFFFE, 0xFFFC, 0xFFF8, 0xFFF0, 0xFFE0,
                                 0xFFC0, 0xFF80, 0xFF00, 0xFE00, 0xFC00, 0xF800};
static const u16 col_to[12] = {0x001, 0x003, 0x007, 0x00F, 0x01F, 0x03F, 0x07F, 0x0FF, 0x1FF, 0x3FF, 0x7FF, 0xFFF};
static inline u16 columns(s16 x, u8 hw)
{
    s16 a = x - hw, b = x + hw;
    if (a < 0)
        a = 0;
    if (b > PF_W - 1)
        b = PF_W - 1;
    /* Wholly off one side: the column at that edge. */
    if (a > b) {
        if (b < 0)
            b = 0;
        else
            a = b;
    }
    return col_from[a >> 4] & col_to[b >> 4];
}

static void plan_steer(u8 i, s8 sky_vy)
{
    s16 gy = e_y[i] >> 4;
    if (gy < -8)
        return;
    const etype_t *t = &etypes[e_type[i]];
    bool weaves = weaving(i);
    /* Moving down the sky faster than it scrolls, it meets the towers below
     * it; slower, those above it come down on it. */
    s8 ahead = (s8)(t->hh + 28);
    if (e_vy[i] <= sky_vy)
        ahead = (s8)-ahead;
    u16 clear = bg_sky_clear(gy - t->hh) & bg_sky_clear(gy + t->hh) & bg_sky_clear(gy + ahead / 2) &
                     bg_sky_clear(gy + ahead);
    s16 cx = (weaves ? e_base[i] : e_x[i]) >> 4;
    u8 hw = (u8)(t->hw + 2 + (weaves ? weave_px(i) : 0));
    u16 need = columns(cx, hw);
    if ((clear & need) == need) {
        e_tx[i] = 0;
        /* Weave wide again only where the whole weave is clear. */
        if (e_amp[i] < 16) {
            u8 full = (u8)(t->hw + (e_type[i] == ET_GUNSHIP ? 40 : e_param[i]));
            need = columns(cx, (u8)(full + 2));
            if ((clear & need) == need && cx - full >= 0 && cx + full < PF_W)
                e_amp[i]++;
        }
        return;
    }
    if (weaves && e_amp[i] > AMP_MIN) {
        e_amp[i]--;
        hw = (u8)(t->hw + 2 + weave_px(i));
    }
    /* The nearest clear place, 8 pixels at a time either way. */
    for (s16 off = 8; off < PF_W; off += 8) {
        for (s8 side = -1; side <= 1; side += 2) {
            /* Keep turning the way it is already going. */
            s16 x = cx + (e_sv[i] < 0 ? -side : side) * off;
            if (x - hw < 0 || x + hw >= PF_W)
                continue;
            need = columns(x, hw);
            if ((clear & need) == need) {
                e_tx[i] = (u8)x;
                return;
            }
        }
    }
}

/* Bank toward the target, or straighten out with none. */
static void steer(u8 i)
{
    s16 want = 0;
    if (e_tx[i]) {
        s16 err = Q4(e_tx[i]) - (weaving(i) ? e_base[i] : e_x[i]);
        if (err > Q4(2) || err < -Q4(2))
            want = err >> 3;
        if (want > STEER_MAX)
            want = STEER_MAX;
        if (want < -STEER_MAX)
            want = -STEER_MAX;
    }
    s16 sv = e_sv[i];
    if (sv < want)
        sv = sv + STEER_ACC < want ? sv + STEER_ACC : want;
    else if (sv > want)
        sv = sv - STEER_ACC > want ? sv - STEER_ACC : want;
    e_sv[i] = (s8)sv;
    e_x[i] += sv;
    e_base[i] += sv;
}

void enemy_damage(u8 i, u8 dmg)
{
    if (e_type[i] == ET_NONE)
        return;
    e_flash[i] = 3;
    if (e_hp[i] <= dmg)
        destroy(i);
    else
        e_hp[i] -= dmg;
}

void enemies_kill_all(void)
{
    for (u8 i = 0; i < EN_N; i++)
        if (e_type[i] != ET_NONE && e_y[i] > 0)
            destroy(i);
}

/* Velocity in Q4 for an angle and a speed in 1/16 px per frame. */
static void set_vel(u8 i, u8 angle, u8 speed)
{
    e_vx[i] = (s16)(((s16)COS8(angle) * speed) >> 7);
    e_vy[i] = (s16)(((s16)SIN8(angle) * speed) >> 7);
}

static u8 aim_at_player(u8 i)
{
    return angle_to((pl_x - e_x[i]) >> 4, (pl_y - e_y[i]) >> 4);
}

static bool on_screen(u8 i)
{
    return e_y[i] > Q4(8) && e_y[i] < Q4(PF_H - 40);
}

static void think(u8 i)
{
    u16 t = e_timer[i]++;
    s16 gx = e_x[i] >> 4, gy = e_y[i] >> 4;
    bool alive = pl_state == PL_ALIVE;

    switch (e_type[i]) {
    case ET_DART:
        if (e_state[i] == 0) {
            e_vy[i] = 40;
            if (e_y[i] >= Q4(e_param[i])) {
                u8 a = aim_at_player(i);
                set_vel(i, a, 44);
                if (alive)
                    bullet_fire(gx, gy + 6, a, 36, BK_PINK);
                e_state[i] = 1;
            }
        }
        break;
    case ET_SAUCER:
        e_vy[i] = 14;
        e_x[i] = e_base[i] + (s16)(((s16)COS8((u8)(t * 3)) * weave_px(i)) >> 3);
        if ((u8)(t + i * 8) % 72 == 40 && on_screen(i) && alive)
            bullet_fan(gx, gy + 4, aim_at_player(i), 30, BK_PINK, 3, 14);
        break;
    case ET_DRONE:
        if (e_state[i] == 0) {
            e_vy[i] = 28;
            if (e_y[i] >= Q4(e_param[i])) {
                e_state[i] = 1;
                e_timer[i] = 0;
            }
        } else if (e_state[i] == 1) {
            e_vy[i] = 0;
            if (t == 20 || t == 70) {
                u8 base = (u8)(t == 20 ? 0 : 16);
                bullet_volley(gx, gy, base, 26, (t == 20) ? BK_BLUE : BK_PINK, (t == 20) ? BK_BLUE : BK_PINK, 8, 32);
                sfx_enemy(SFX_ENEMY_FIRE, SFX_PRI_FIRE);
            }
            if (t > 120) {
                e_state[i] = 2;
            }
        } else {
            e_vy[i] = -24;
        }
        break;
    case ET_GUNSHIP:
        if (e_state[i] == 0) {
            e_vy[i] = 12;
            if (e_y[i] >= Q4(e_param[i])) {
                e_state[i] = 1;
                e_timer[i] = 0;
            }
        } else if (e_state[i] == 1) {
            e_vy[i] = 0;
            e_x[i] = e_base[i] + (s16)(((s16)SIN8((u8)t) * weave_px(i)) >> 3);
            if (alive && (t % 48) == 24) {
                for (s8 k = -1; k <= 1; k++)
                    bullet_fire(gx + k * 8, gy + 14, ANG_DOWN, 40, BK_NEEDLE);
            }
            if (alive && (t % 96) == 60)
                bullet_fan(gx, gy + 8, aim_at_player(i), 24, BK_BLUE_BIG, 3, 20);
            if (t > 560)
                e_state[i] = 2;
        } else {
            e_vy[i] = -16;
        }
        break;
    case ET_TURRET: {
        u8 a = aim_at_player(i);
        e_aim[i] = (u8)(((u8)(a - ANG_DOWN + 16)) >> 5);
        if ((u8)(t + i * 13) % 80 == 0 && on_screen(i) && alive) {
            bullet_fire(gx + (COS8(a) >> 4), gy + (SIN8(a) >> 4), a, 28, BK_BLUE);
            sfx_enemy(SFX_ENEMY_FIRE, SFX_PRI_FIRE);
        }
        break;
    }
    case ET_TANK: {
        /* Drives along its road; the turret tracks the player. */
        u8 sp = e_param[i] & 0x7F;
        e_vx[i] = (e_param[i] & 0x80) ? -(s16)sp : (s16)sp;
        u8 a = aim_at_player(i);
        e_aim[i] = (u8)(((u8)(a - ANG_DOWN + 16)) >> 5);
        if ((u8)(t + i * 11) % 90 == 30 && on_screen(i) && alive) {
            bullet_fire(gx + (COS8(a) >> 4), gy + (SIN8(a) >> 4), a, 26, BK_PINK);
            sfx_enemy(SFX_ENEMY_FIRE, SFX_PRI_FIRE);
        }
        break;
    }
    case ET_WASP:
        /* Weaves down; stings once on the way. */
        e_vy[i] = 26;
        e_x[i] = e_base[i] + (s16)(((s16)SIN8((u8)(t * 4)) * weave_px(i)) >> 3);
        if (t == 40 && alive) {
            u8 a = aim_at_player(i);
            for (s8 k = -1; k <= 1; k++)
                bullet_fire(gx, gy + 6, (u8)(a + k * 10), 38, BK_NEEDLE);
        }
        break;
    case ET_TRAIN:
        /* Rolls up the track; gun cars shoot, the locomotive sprays pink. */
        e_vy[i] = -6;
        if (alive && on_screen(i)) {
            u8 c = (u8)((t + i * 19) % 96);
            if (e_param[i] && c == 0)
                bullet_fire(gx, gy - 6, aim_at_player(i), 30, BK_BLUE);
            else if (!e_param[i] && c == 48)
                bullet_fan(gx, gy + 12, ANG_DOWN, 24, BK_PINK, 5, 14);
        }
        break;
    case ET_GUNBOAT:
        /* Sails up against the scroll; aimed fans and a pink ring. */
        e_vy[i] = -3;
        if (alive && on_screen(i)) {
            u8 c = (u8)((t + i * 23) % 120);
            if (c == 0)
                bullet_fan(gx, gy - 8, aim_at_player(i), 26, BK_BLUE, 3, 14);
            else if (c == 60) {
                bullet_volley(gx, gy, (u8)(t & 31), 22, BK_PINK, BK_PINK, 8, 32);
                sfx_enemy(SFX_ENEMY_FIRE, SFX_PRI_FIRE);
            }
        }
        break;
    }
}

static void draw(u8 i)
{
    u8 type = e_type[i];
    const etype_t *t = &etypes[type];
    s16 x = (s16)(PF_X + (e_x[i] >> 4) - (t->w >> 1)), y = (s16)((e_y[i] >> 4) - (t->h >> 1));
    if (x <= PF_X - 32 || x >= PF_X + PF_W || y <= -32 || y >= SCREEN_H)
        return;
    /* A hit flashes: MGF's all-white FLASH palette; PAL0's colours here. */
    u8 pal = e_flash[i] ? PAL_FIRE : PAL_ENEMY;
    u8 cells = t->w >> 3;
    spr_add(EN_GROUND(type) ? SG_GROUND : SG_ENEMY, x, y, (u8)SPRITE_SIZE(cells, cells),
            TILE_ATTR_FULL(pal, FALSE, FALSE, e_flip[i], en_vt[type][e_color[i]] + e_frame[i] * cells * cells));
}

void enemies_update(u8 scroll)
{
    u8 anim = (u8)(frame_count >> 3);
    /* How fast the sky slides down the screen, Q4. */
    s8 sky_vy = (s8)(((u16)stage->speed * stage->gfx->sky_speed) >> 6);
    for (u8 i = 0; i < EN_N; i++) {
        u8 type = e_type[i];
        if (type == ET_NONE)
            continue;
        think(i);
        if (EN_GROUND(type))
            e_y[i] += (s16)scroll << 4;
        else if (bg_hazard) {
            if ((i ^ frame_count) & 1)
                plan_steer(i, sky_vy);
            steer(i);
        }
        e_x[i] += e_vx[i];
        e_y[i] += e_vy[i];
        if (e_y[i] > Q4(PF_H + 40) || e_x[i] < Q4(-40) || e_x[i] > Q4(PF_W + 40) ||
            (e_y[i] < Q4(-48) && e_vy[i] < 0)) {
            kill(i);
            continue;
        }

        const etype_t *t = &etypes[type];
        s16 gx = e_x[i] >> 4, gy = e_y[i] >> 4;
        tgt_add(gx, gy, t->hw, t->hh, i);
        u8 f;
        if (type == ET_TURRET)
            f = e_aim[i];
        else if (type == ET_TANK) {
            /* Facing left is the right-facing image flipped, so the aim flips too. */
            bool left = e_param[i] & 0x80;
            f = left ? (u8)((8 - e_aim[i]) & 7) : e_aim[i];
            e_flip[i] = left;
        } else if (type == ET_TRAIN)
            f = e_param[i] ? 1 : 0;
        else
            f = (u8)(anim % t->frames);
        e_frame[i] = f;
        draw(i);
        if (e_flash[i])
            e_flash[i]--;
    }
}

void enemies_draw(void)
{
    for (u8 i = 0; i < EN_N; i++)
        if (e_type[i] != ET_NONE)
            draw(i);
}
