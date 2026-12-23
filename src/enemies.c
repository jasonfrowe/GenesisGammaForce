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
    [ET_TRAIN] = {24, 800, 7, 14, 32, 32, 1},
};

/* Where the stage loaded each type's art in each colour, 0 if it didn't.
 * MGF kept every colour in one copy of the art and switched palettes;
 * the enemies here share PAL1, so each colour is its own copy. */
static u16 en_vt[ET_COUNT][4];
volatile u8 enemy_no_art;
/* For weighing the weapons (gtools/balance.py): enemies that came, those destroyed, and their HP. */
volatile u16 en_came, en_killed, en_killed_hp;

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
        tiles_dma(a->sh->tiles, vt, n);
        en_vt[a->type][a->color] = vt;
        vt += n;
    }
}

/* MGF kept an array per field, which suits the 6502; the 68000 reaches a
 * field through a pointer in half the time, and there are a dozen a frame. */
typedef struct
{
    s16 x, y, vx, vy, base; /* Q4 */
    u16 timer;
    u16 vt;     /* its art's first tile */
    u8 type, color, hp, state, flash, param;
    u8 aim;
    /* Steering round towers: sideways speed (Q4), the x it is making for (0
     * for none), and how wide it weaves, in sixteenths of its full weave. */
    s8 sv;
    u8 tx, amp;
    u8 frame; /* the frame drawn, and the tank's mirroring */
    bool flip;
    u8 i; /* its slot, which staggers what it does */
    u8 pad;
} enemy_t;
static enemy_t en[EN_N];

void enemies_reset(void)
{
    for (u8 i = 0; i < EN_N; i++)
        en[i].type = ET_NONE;
}

u8 enemies_alive(void)
{
    u8 n = 0;
    for (u8 i = 0; i < EN_N; i++)
        if (en[i].type != ET_NONE)
            n++;
    return n;
}

/*
 * The bigger enemies toughen as the game goes on: a quarter more hit points
 * once three stages are done, a half more after six. (Not MGF's: the weapons
 * grow, and its last stage threw no more at them than its first.) Stages done
 * since the game began, not the stage's number: a game can begin at stage 9,
 * its weapons at LV1. The small fry still die to one good hit, and all pay the
 * same points and experience.
 */
#define TOUGH_HP 8 /* hit points that make an enemy a bigger one: a turret's */
static u8 spawn_hp(u8 type)
{
    u8 hp = etypes[type].hp, done = stages_done;
    if (hp < TOUGH_HP || done < 3)
        return hp;
    return (u8)(hp + ((hp * (done < 6 ? 1 : 2) + 3) >> 2));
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
        enemy_t *e = &en[j];
        if (e->type != ET_NONE)
            continue;
        memset(e, 0, sizeof(*e));
        e->type = type;
        e->color = color;
        e->hp = spawn_hp(type);
        e->param = param;
        e->x = e->base = Q4(gx);
        e->y = Q4(gy);
        e->amp = 16;
        e->i = j;
        e->vt = en_vt[type][color];
        en_came++;
        return (s8)j;
    }
    return -1;
}

static void kill(enemy_t *e)
{
    e->type = ET_NONE;
}

static void destroy(enemy_t *e)
{
    s16 gx = e->x >> 4, gy = e->y >> 4;
    const etype_t *t = &etypes[e->type];
    if (e->type == ET_GUNSHIP || e->type == ET_GUNBOAT || e->type == ET_TRAIN) {
        fx_explode(gx, gy, 1);
        fx_explode(gx - 10, gy - 8, 0);
        fx_explode(gx + 10, gy + 6, 0);
        sfx_enemy(SFX_BIG_EXPLODE, SFX_PRI_DESTROY);
    } else {
        fx_explode(gx, gy, e->type == ET_DRONE);
        sfx_enemy(SFX_EXPLODE, SFX_PRI_DESTROY);
    }
    en_killed++;
    en_killed_hp += spawn_hp(e->type);
    score_add(t->score);
    weapon_xp((u8)(1 + (t->hp >> 2)));
    u16 bonus = chain_kill(e->color);
    if (bonus)
        stage_chain_popup(bonus);
    kill(e);
}

/*
 * Flying enemies steer around towers. The waves are laid out clear of
 * them (tools/art/airpath.py), so this is for what that cannot plan: a
 * drone or gunship holding station while the sky slides under it, a dart
 * once it has turned on the player. Every fourth frame (MGF: every other,
 * so what it does here goes in double steps) each one looks at
 * the sky rows it covers and the ones it will meet next, and if a tower
 * is in its way picks the nearest place across that is clear; then it
 * banks toward it, gathering sideways speed and easing off as it arrives,
 * and weaves narrower meanwhile. Clear again, it straightens out.
 */
#define STEER_MAX 28 /* sideways speed, Q4: 1.75 px per frame */
#define STEER_ACC 3  /* and how fast that changes */
#define AMP_MIN 5

static bool weaving(enemy_t *e)
{
    u8 t = e->type;
    return t == ET_SAUCER || t == ET_WASP || (t == ET_GUNSHIP && e->state == 1);
}

/* The weave's half width in pixels, narrowed as it steers. */
static u8 weave_px(enemy_t *e)
{
    u8 full = e->type == ET_GUNSHIP ? 40 : e->param;
    return e->amp == 16 ? full : (u8)((full * e->amp) >> 4);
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

static void plan_steer(enemy_t *e, s8 sky_vy)
{
    s16 gy = e->y >> 4;
    if (gy < -8)
        return;
    const etype_t *t = &etypes[e->type];
    bool weaves = weaving(e);
    /* Moving down the sky faster than it scrolls, it meets the towers below
     * it; slower, those above it come down on it. */
    s8 ahead = (s8)(t->hh + 28);
    if (e->vy <= sky_vy)
        ahead = (s8)-ahead;
    u16 clear = bg_sky_clear(gy - t->hh) & bg_sky_clear(gy + t->hh) & bg_sky_clear(gy + ahead / 2) &
                     bg_sky_clear(gy + ahead);
    s16 cx = (weaves ? e->base : e->x) >> 4;
    u8 hw = (u8)(t->hw + 2 + (weaves ? weave_px(e) : 0));
    u16 need = columns(cx, hw);
    if ((clear & need) == need) {
        e->tx = 0;
        /* Weave wide again only where the whole weave is clear. */
        if (e->amp < 16) {
            u8 full = (u8)(t->hw + (e->type == ET_GUNSHIP ? 40 : e->param));
            need = columns(cx, (u8)(full + 2));
            if ((clear & need) == need && cx - full >= 0 && cx + full < PF_W)
                e->amp += e->amp < 15 ? 2 : 1;
        }
        return;
    }
    if (weaves && e->amp > AMP_MIN + 1) {
        e->amp -= 2;
        hw = (u8)(t->hw + 2 + weave_px(e));
    }
    /* The place it is already making for, while that stays clear. MGF looked
     * afresh every time, up to 46 places: two gunships doing it at once took
     * the 68000 half the frame. And enemies take turns to look, a quarter of
     * them at a time. */
    if (e->tx) {
        need = columns(e->tx, hw);
        if ((clear & need) == need)
            return;
    }
    if (((frame_count >> 1) ^ (e->i >> 1)) & 3)
        return;
    /* The nearest clear place, 8 pixels at a time either way. */
    for (s16 off = 8; off < PF_W; off += 8) {
        for (s8 side = -1; side <= 1; side += 2) {
            /* Keep turning the way it is already going. */
            s16 x = cx + (e->sv < 0 ? -side : side) * off;
            if (x - hw < 0 || x + hw >= PF_W)
                continue;
            need = col_from[(x - hw) >> 4] & col_to[(x + hw) >> 4]; /* columns(), on the screen for sure */
            if ((clear & need) == need) {
                e->tx = (u8)x;
                return;
            }
        }
    }
}

/* Bank toward the target, or straighten out with none. */
static void steer(enemy_t *e)
{
    s16 want = 0;
    if (e->tx) {
        s16 err = Q4(e->tx) - (weaving(e) ? e->base : e->x);
        if (err > Q4(2) || err < -Q4(2))
            want = err >> 3;
        if (want > STEER_MAX)
            want = STEER_MAX;
        if (want < -STEER_MAX)
            want = -STEER_MAX;
    }
    s16 sv = e->sv;
    if (sv < want)
        sv = sv + STEER_ACC < want ? sv + STEER_ACC : want;
    else if (sv > want)
        sv = sv - STEER_ACC > want ? sv - STEER_ACC : want;
    e->sv = (s8)sv;
    e->x += sv;
    e->base += sv;
}

void enemy_damage(u8 i, u8 dmg)
{
    enemy_t *e = &en[i];
    if (e->type == ET_NONE)
        return;
    e->flash = 3;
    if (e->hp <= dmg)
        destroy(e);
    else
        e->hp -= dmg;
}

void enemies_kill_all(void)
{
    for (u8 i = 0; i < EN_N; i++)
        if (en[i].type != ET_NONE && en[i].y > 0)
            destroy(&en[i]);
}

/* Velocity in Q4 for an angle and a speed in 1/16 px per frame. */
static void set_vel(enemy_t *e, u8 angle, u8 speed)
{
    e->vx = (s16)(((s16)COS8(angle) * speed) >> 7);
    e->vy = (s16)(((s16)SIN8(angle) * speed) >> 7);
}

static u8 aim_at_player(enemy_t *e)
{
    return angle_to((pl_x - e->x) >> 4, (pl_y - e->y) >> 4);
}

static bool on_screen(enemy_t *e)
{
    return e->y > Q4(8) && e->y < Q4(PF_H - 40);
}

static void think(enemy_t *e)
{
    u16 t = e->timer++;
    s16 gx = e->x >> 4, gy = e->y >> 4;
    bool alive = pl_state == PL_ALIVE;

    switch (e->type) {
    case ET_DART:
        if (e->state == 0) {
            e->vy = 40;
            if (e->y >= Q4(e->param)) {
                u8 a = aim_at_player(e);
                set_vel(e, a, 44);
                if (alive)
                    bullet_fire(gx, gy + 6, a, 36, BK_PINK);
                e->state = 1;
            }
        }
        break;
    case ET_SAUCER:
        e->vy = 14;
        e->x = e->base + (s16)(((s16)COS8((u8)(t * 3)) * weave_px(e)) >> 3);
        if ((u8)(t + e->i * 8) % 72 == 40 && on_screen(e) && alive)
            bullet_fan(gx, gy + 4, aim_at_player(e), 30, BK_PINK, 3, 14);
        break;
    case ET_DRONE:
        if (e->state == 0) {
            e->vy = 28;
            if (e->y >= Q4(e->param)) {
                e->state = 1;
                e->timer = 0;
            }
        } else if (e->state == 1) {
            e->vy = 0;
            if (t == 20 || t == 70) {
                u8 base = (u8)(t == 20 ? 0 : 16);
                bullet_volley(gx, gy, base, 26, (t == 20) ? BK_BLUE : BK_PINK, (t == 20) ? BK_BLUE : BK_PINK, 8, 32);
                sfx_enemy(SFX_ENEMY_FIRE, SFX_PRI_FIRE);
            }
            if (t > 120) {
                e->state = 2;
            }
        } else {
            e->vy = -24;
        }
        break;
    case ET_GUNSHIP:
        if (e->state == 0) {
            e->vy = 12;
            if (e->y >= Q4(e->param)) {
                e->state = 1;
                e->timer = 0;
            }
        } else if (e->state == 1) {
            e->vy = 0;
            e->x = e->base + (s16)(((s16)SIN8((u8)t) * weave_px(e)) >> 3);
            if (alive && (t % 48) == 24) {
                for (s8 k = -1; k <= 1; k++)
                    bullet_fire(gx + k * 8, gy + 14, ANG_DOWN, 40, BK_NEEDLE);
            }
            if (alive && (t % 96) == 60)
                bullet_fan(gx, gy + 8, aim_at_player(e), 24, BK_BLUE_BIG, 3, 20);
            if (t > 560)
                e->state = 2;
        } else {
            e->vy = -16;
        }
        break;
    case ET_TURRET: {
        bool shoot = (u8)(t + e->i * 13) % 80 == 0 && on_screen(e) && alive;
        /* It has 8 ways to point: every fourth frame is often enough. */
        if (!shoot && ((t + e->i) & 3))
            break;
        u8 a = aim_at_player(e);
        e->aim = (u8)(((u8)(a - ANG_DOWN + 16)) >> 5);
        if (shoot) {
            bullet_fire(gx + (COS8(a) >> 4), gy + (SIN8(a) >> 4), a, 28, BK_BLUE);
            sfx_enemy(SFX_ENEMY_FIRE, SFX_PRI_FIRE);
        }
        break;
    }
    case ET_TANK: {
        /* Drives along its road; the turret tracks the player. */
        u8 sp = e->param & 0x7F;
        e->vx = (e->param & 0x80) ? -(s16)sp : (s16)sp;
        bool shoot = (u8)(t + e->i * 11) % 90 == 30 && on_screen(e) && alive;
        if (!shoot && ((t + e->i) & 3))
            break;
        u8 a = aim_at_player(e);
        e->aim = (u8)(((u8)(a - ANG_DOWN + 16)) >> 5);
        if (shoot) {
            bullet_fire(gx + (COS8(a) >> 4), gy + (SIN8(a) >> 4), a, 26, BK_PINK);
            sfx_enemy(SFX_ENEMY_FIRE, SFX_PRI_FIRE);
        }
        break;
    }
    case ET_WASP:
        /* Weaves down; stings once on the way. */
        e->vy = 26;
        e->x = e->base + (s16)(((s16)SIN8((u8)(t * 4)) * weave_px(e)) >> 3);
        if (t == 40 && alive) {
            u8 a = aim_at_player(e);
            bullet_fan(gx, gy + 6, a, 38, BK_NEEDLE, 3, 10);
        }
        break;
    case ET_TRAIN:
        /* Rolls up the track; gun cars shoot, the locomotive sprays pink. */
        e->vy = -6;
        if (alive && on_screen(e)) {
            u8 c = (u8)((t + e->i * 19) % 96);
            if (e->param && c == 0)
                bullet_fire(gx, gy - 6, aim_at_player(e), 30, BK_BLUE);
            else if (!e->param && c == 48)
                bullet_fan(gx, gy + 12, ANG_DOWN, 24, BK_PINK, 5, 14);
        }
        break;
    case ET_GUNBOAT:
        /* Sails up against the scroll; aimed fans and a pink ring. */
        e->vy = -3;
        if (alive && on_screen(e)) {
            u8 c = (u8)((t + e->i * 23) % 120);
            if (c == 0)
                bullet_fan(gx, gy - 8, aim_at_player(e), 26, BK_BLUE, 3, 14);
            else if (c == 60) {
                bullet_volley(gx, gy, (u8)(t & 31), 22, BK_PINK, BK_PINK, 8, 32);
                sfx_enemy(SFX_ENEMY_FIRE, SFX_PRI_FIRE);
            }
        }
        break;
    }
}

static void draw(enemy_t *e)
{
    u8 type = e->type;
    const etype_t *t = &etypes[type];
    s16 x = (s16)(PF_X + (e->x >> 4) - (t->w >> 1)), y = (s16)((e->y >> 4) - (t->h >> 1));
    if (x <= PF_X - 32 || x >= PF_X + PF_W || y <= -32 || y >= SCREEN_H)
        return;
    /* A hit flashes: MGF's all-white FLASH palette; PAL0's colours here. */
    u8 pal = e->flash ? PAL_FIRE : PAL_ENEMY;
    u8 cells = t->w >> 3;
    spr_add(EN_GROUND(type) ? SG_GROUND : SG_ENEMY, x, y, (u8)SPRITE_SIZE(cells, cells),
            TILE_ATTR_FULL(pal, FALSE, FALSE, e->flip, e->vt + e->frame * (cells == 2 ? 4 : 16)));
}

void enemies_update(u8 scroll)
{
    u8 anim = (u8)(frame_count >> 3);
    /* How fast the sky slides down the screen, Q4. */
    s8 sky_vy = (s8)(((u16)stage->speed * stage->gfx->sky_speed) >> 6);
    enemy_t *e = en;
    for (u8 i = 0; i < EN_N; i++, e++) {
        u8 type = e->type;
        if (type == ET_NONE)
            continue;
        think(e);
        if (EN_GROUND(type))
            e->y += (s16)scroll << 4;
        else if (bg_hazard) {
            if (((i ^ frame_count) & 3) == 0)
                plan_steer(e, sky_vy);
            steer(e);
        }
        e->x += e->vx;
        e->y += e->vy;
        if (e->y > Q4(PF_H + 40) || e->x < Q4(-40) || e->x > Q4(PF_W + 40) ||
            (e->y < Q4(-48) && e->vy < 0)) {
            kill(e);
            continue;
        }

        const etype_t *t = &etypes[type];
        s16 gx = e->x >> 4, gy = e->y >> 4;
        tgt_add(gx, gy, t->hw, t->hh, i);
        u8 f;
        if (type == ET_TURRET)
            f = e->aim;
        else if (type == ET_TANK) {
            /* Facing left is the right-facing image flipped, so the aim flips too. */
            bool left = e->param & 0x80;
            f = left ? (u8)((8 - e->aim) & 7) : e->aim;
            e->flip = left;
        } else if (type == ET_TRAIN)
            f = e->param ? 1 : 0;
        else
            f = anim & (t->frames - 1); /* 1, 2 or 4 */
        e->frame = f;
        draw(e);
        if (e->flash)
            e->flash--;
    }
}

/* The ship's body, half as wide and high, for flying into an enemy: well
 * inside its 24 x 24 pixels, but more than the 3 that a bullet has to hit. */
#define BODY_W 4
#define BODY_H 6

volatile u8 enemy_touch;

/* Call it while the targets are the enemies alone, before boss_update(). */
bool enemies_touch(void)
{
    u8 x0 = (u8)(pl_bx - BODY_W), x1 = (u8)(pl_bx + BODY_W);
    u8 y0 = (u8)(pl_by - BODY_H), y1 = (u8)(pl_by + BODY_H);
    enemy_touch = ET_NONE;
    const tgt_t *t = tgt;
    for (u8 i = tgt_n; i; i--, t++) {
        if (t->y1 > y0 && t->y0 < y1 && t->x1 > x0 && t->x0 < x1) {
            u8 type = en[t->ref].type;
            if (!EN_GROUND(type)) {
                enemy_touch = type;
                return TRUE;
            }
        }
    }
    return FALSE;
}

void enemies_draw(void)
{
    for (u8 i = 0; i < EN_N; i++)
        if (en[i].type != ET_NONE)
            draw(&en[i]);
}
