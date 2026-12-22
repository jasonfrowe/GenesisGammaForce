#include "bg.h"
#include "boss.h"
#include "bullets.h"
#include "enemies.h"
#include "fx.h"
#include "game.h"
#include "hud.h"
#include "player.h"
#include "score.h"
#include "sfx.h"
#include "sprites.h"
#include "stage.h"
#include "vram.h"
#include "targets.h"
#include "util.h"

enum
{
    BS_OFF,
    BS_ENTER,
    BS_FIGHT,
    BS_DYING,
    BS_ESCAPE,
    BS_DONE,
};

u16 boss_t, boss_fight_t;
s16 boss_x, boss_y;
s16 part_px[BOSS_PARTS_MAX], part_py[BOSS_PARTS_MAX];
u16 part_hp[BOSS_PARTS_MAX];
bool part_dead[BOSS_PARTS_MAX];
bool part_shut[BOSS_PARTS_MAX];
volatile u16 boss_limit;
u8 part_aim[BOSS_PARTS_MAX];
u8 boss_destruction;
bool boss_escaped;

static const boss_def_t *def;

/* ---- scripted bosses ---------------------------------------------- */

static u8 orbit, swing, spin[16];
/* Frames to each pattern's next volley, and (a bit each) those due. MGF took
 * boss_t % period for each, every frame: 140 cycles a divide here. */
static u8 due_in[16];
static u16 due;
/* The center's path over the last TRAIL frames, for chains. (MGF kept bytes;
 * the wyrm here goes lower than y + 64 fits in one.) */
#define TRAIL 128
static s16 trail_x[TRAIL], trail_y[TRAIL];
static u8 trail_i;

void boss_spray(s16 x, s16 y, u8 speed)
{
    u8 a = angle_to((pl_x >> 4) - x, (pl_y >> 4) - y);
    s8 off = (s8)(((s16)COS8(swing) * 11) >> 7);
    swing += 16;
    bullet_fire(x, y, (u8)(a + off), speed, BK_PINK);
    bullet_fire(x, y, (u8)(a - off), speed, BK_BLUE);
}

/* Is the core shut: does a part that guards it still stand? */
static void check_guards(void)
{
    if (!def->guard_n)
        return;
    u8 down = 0;
    for (u8 k = 0; k < def->guard_n; k++)
        down += part_dead[def->guard_first + k];
    part_shut[def->core] = down < (def->guard_open ? def->guard_open : def->guard_n);
}

static bool core_angry(void)
{
    return part_hp[def->core] < def->parts[def->core].hp / 2;
}

static bool script_enter(void)
{
    boss_y += def->motion->enter_speed;
    return boss_y >= Q4(def->motion->y);
}

void boss_script_attack(void)
{
    u16 t = boss_t;
    const pattern_t *p = def->patterns;
    u16 bit = 1;
    for (u8 k = 0; k < def->n_patterns; k++, p++, bit <<= 1)
        if (--due_in[k] == 0) {
            due_in[k] = p->period;
            due |= bit;
        }
    if (!due)
        return;
    /* One volley a frame: aiming and launching a ring costs a tenth of it, and
     * three on the same frame made it late. The others go on the next ones. */
    bool angry = core_angry();
    p = def->patterns;
    bit = 1;
    for (u8 k = 0; k < def->n_patterns; k++, p++, bit <<= 1) {
        if (!(due & bit))
            continue;
        due &= (u16)~bit;
        u8 i = p->part;
        if (part_dead[i])
            continue;
        if ((p->when == WHEN_ANGRY && !angry) || (p->when == WHEN_DEAD && !part_dead[p->arg]) ||
            (p->when == WHEN_LATE && !angry && t < 3600) || (p->when >= WHEN_OPEN && part_shut[def->core]) ||
            (p->when == WHEN_WILD && !angry))
            continue;
        s16 x = part_px[i], y = part_py[i];
        if (y < 0 || y >= PF_H)
            continue;
        if (def->bullet_cap && p->kind != PT_SPAWN && bullet_count + p->count > def->bullet_cap)
            continue;
        u8 a;
        switch (p->kind) {
        case PT_AIM:
        case PT_DOWN:
            a = p->kind == PT_AIM ? angle_to((pl_x >> 4) - x, (pl_y >> 4) - y) : ANG_DOWN;
            bullet_fan(x, y, a, p->speed, p->bullet, p->count, p->step);
            break;
        case PT_RING:
        case PT_MIXED:
        case PT_SPIRAL: {
            u8 s = spin[k & 15];
            u8 gap = (u8)(256 / p->count);
            u8 other = p->kind == PT_MIXED ? BK_PINK + BK_BLUE - p->bullet : p->bullet;
            bullet_volley(x, y, s, p->speed, p->bullet, other, p->count, gap);
            spin[k & 15] = (u8)(s + p->step);
            break;
        }
        case PT_SPRAY:
            boss_spray(x, y, p->speed);
            break;
        case PT_SPAWN:
            enemy_spawn(p->arg, p->step, x, y, 0);
            break;
        }
        if (p->count >= 5)
            sfx_enemy(SFX_ENEMY_FIRE, SFX_PRI_FIRE);
        return;
    }
}

void boss_script_fight(void)
{
    const motion_t *m = def->motion;
    u16 t = boss_fight_t;
    boss_x = Q4(PF_W / 2) + (s16)(((s16)SIN8((u8)(t >> m->rate_x)) * m->amp_x) >> 3);
    boss_y = Q4(m->y) + (s16)(((s16)SIN8((u8)(t >> m->rate_y)) * m->amp_y) >> 3);
    /* Turrets track the player, each every fourth frame (MGF: every one). */
    for (u8 i = 0; i < def->n; i++)
        if (((i ^ t) & 3) == 0 && def->parts[i].kind == PK_TURRET && !part_dead[i])
            boss_aim(i);
    if (pl_state == PL_ALIVE)
        boss_script_attack();
}

static void script_place(void)
{
    const motion_t *m = def->motion;
    if (m->orbit_n) {
        u8 fallen = 0;
        for (u8 k = 0; k < m->orbit_n; k++)
            fallen += part_dead[m->orbit_first + k];
        orbit += (u8)(1 + fallen);
        s16 cx = boss_x >> 4, cy = boss_y >> 4;
        u8 gap = (u8)(256 / m->orbit_n);
        for (u8 k = 0; k < m->orbit_n; k++) {
            u8 a = (u8)(orbit + k * gap);
            part_px[m->orbit_first + k] = cx + (s16)(((s16)COS8(a) * m->orbit_rx) >> 7);
            part_py[m->orbit_first + k] = cy + (s16)(((s16)SIN8(a) * m->orbit_ry) >> 7);
        }
    }
    if (m->chain_n) {
        /* The links nearest the center are the last parts, drawn on top. */
        trail_i = (u8)((trail_i + 1) & (TRAIL - 1));
        trail_x[trail_i] = (s16)(boss_x >> 4);
        trail_y[trail_i] = (s16)(boss_y >> 4);
        u8 last = (u8)(m->chain_first + m->chain_n - 1);
        for (u8 k = 0; k < m->chain_n; k++) {
            u8 j = (u8)((trail_i - (k + 1) * m->chain_gap) & (TRAIL - 1));
            part_px[last - k] = trail_x[j];
            part_py[last - k] = trail_y[j];
        }
    }
}
static u8 state;
static u16 state_t;

/*
 * Reinforcements: with the core below half, fighters come down to defend it,
 * a wave every ESCORT_EVERY frames while it stands, four at most (a boss is no
 * place to farm them). AtariGammaForce's LEVIATHAN does this, and its HALO
 * STATION calls gunships; here every boss does. Every stage has this art.
 */
#define ESCORT_EVERY 420
#define ESCORT_CROWD 4 /* wait while this many fly already */
static const wave_t escorts[] = {
    /* at (unused), type, color, x, dx, count, gap, param */
    {0, ET_DART, COL_RED, 24, 72, 3, 14, 60},
    {0, ET_SAUCER, COL_BLUE, 48, 96, 2, 20, 30},
    {0, ET_DART, COL_YELLOW, 168, -72, 3, 14, 60},
    {0, ET_DRONE, COL_RED, 32, 128, 2, 24, 50},
};
/* HALO STATION's second wave: the 7800's pair of gunships, one at a time here. */
static const wave_t escort_gunship = {0, ET_GUNSHIP, COL_GRAY, 96, 0, 1, 1, 40};
volatile u8 boss_escorts; /* waves sent; volatile for the play scripts */
static u16 escort_t;

static void send_escorts(void)
{
    if (escort_t) {
        escort_t--;
        return;
    }
    if (boss_escorts >= sizeof(escorts) / sizeof(escorts[0]) || pl_state != PL_ALIVE || !core_angry() ||
        enemies_alive() >= ESCORT_CROWD)
        return;
    stage_escort(boss_escorts == 1 && def->gunship ? &escort_gunship : &escorts[boss_escorts]);
    if (!boss_escorts)
        sfx_enemy(SFX_WARNING, SFX_PRI_EVENT);
    boss_escorts++;
    escort_t = ESCORT_EVERY;
}
static u8 flash[BOSS_PARTS_MAX];
static u8 shown_pct = 0xFF, shown_hp = 0xFF;

static void finish(void)
{
    if (def && def->hull)
        bg_layer_hide();
    if (def && def->finish)
        def->finish();
}

void boss_reset(void)
{
    if (state != BS_OFF && state != BS_DONE)
        finish();
    state = BS_OFF;
    def = 0;
    shown_pct = shown_hp = 0xFF;
}

void boss_start(const boss_def_t *d)
{
    def = d;
    state = BS_ENTER;
    boss_t = boss_fight_t = state_t = 0;
    boss_x = Q4(PF_W / 2);
    boss_y = Q4(-60);
    boss_destruction = 0;
    boss_escaped = FALSE;
    for (u8 i = 0; i < def->n; i++) {
        const part_t *p = &def->parts[i];
        part_hp[i] = p->hp;
        flash[i] = 0;
        part_shut[i] = FALSE;
        part_dead[i] = FALSE;
        part_aim[i] = 0;
        (void)p;
    }
    if (def->hull) {
        bg_layer_show(); /* its map came fresh with the boss's art */
        boss_y = Q4(-(def->hull->h * 8) - 8);
    }
    boss_limit = def->time_limit;
    check_guards();
    orbit = swing = 0;
    boss_escorts = 0;
    escort_t = 0;
    for (u8 k = 0; k < 16; k++)
        spin[k] = 0;
    due = 0;
    for (u8 k = 0; k < def->n_patterns; k++)
        due_in[k] = (u8)(def->patterns[k].phase + 1);
    for (u8 k = 0; k < TRAIL; k++) {
        trail_x[k] = (s16)(boss_x >> 4);
        trail_y[k] = (s16)(boss_y >> 4);
    }
    if (def->start)
        def->start();
    shown_pct = shown_hp = 0xFF;
}

bool boss_done(void)
{
    return state == BS_DONE;
}

bool boss_fighting(void)
{
    return state == BS_FIGHT;
}

u8 boss_aim(u8 i)
{
    u8 a = angle_to((pl_x >> 4) - part_px[i], (pl_y >> 4) - part_py[i]);
    part_aim[i] = (u8)(((u8)(a - ANG_DOWN + 16)) >> 5);
    return a;
}

static void destroy_part(u8 i, bool scored)
{
    if (part_dead[i])
        return;
    const part_t *p = &def->parts[i];
    part_dead[i] = TRUE;
    part_hp[i] = 0;
    check_guards();
    s16 x = part_px[i], y = part_py[i];
    fx_explode(x, y, p->w >= 32);
    if (p->h >= 64) {
        fx_explode(x, y - 20, 1);
        fx_explode(x, y + 20, 0);
    }
    sfx_enemy(SFX_BIG_EXPLODE, SFX_PRI_EVENT);
    if (scored) {
        boss_destruction += p->weight;
        score_add(p->score);
        weapon_xp((u8)(2 + (p->weight >> 1)));
    }
    const hull_t *h = def->hull;
    if (h && h->socket[i][0] != NO_SOCKET) {
        /* A crater in the hull where it stood. */
        u8 c = h->socket[i][0], r = h->socket[i][1];
        if (p->w >= 32) {
            bg_layer_tile(c, r, h->crater_big);
            bg_layer_tile((u8)(c + 1), r, (u8)(h->crater_big + 1));
            bg_layer_tile(c, (u8)(r + 1), (u8)(h->crater_big + 2));
            bg_layer_tile((u8)(c + 1), (u8)(r + 1), (u8)(h->crater_big + 3));
        } else {
            bg_layer_tile(c, r, h->crater);
            if (p->h >= 32)
                bg_layer_tile(c, (u8)(r + 1), h->crater);
        }
    }
    if (def->destroyed)
        def->destroyed(i);
    /* Parts mounted on this one go with it. */
    for (u8 k = 0; k < def->n; k++)
        if (def->parts[k].parent == i)
            destroy_part(k, scored);
}

void boss_regrow(u8 i)
{
    if (!part_dead[i])
        return;
    part_dead[i] = FALSE;
    part_hp[i] = def->parts[i].hp;
    flash[i] = 0;
    boss_destruction -= def->parts[i].weight; /* it counts again when it falls again */
}

void boss_damage(u8 i, u8 dmg)
{
    if (state != BS_FIGHT || i >= def->n || part_dead[i])
        return;
    if (part_shut[i] || ((def->parts[i].opt & PART_HYPER) && hit_weapon != WP_HYPER))
        return;
    flash[i] = 3;
    if ((boss_t & 7) == 0)
        sfx_enemy(SFX_BOSS_HIT, SFX_PRI_FIRE);
    score_add((u16)dmg * 20); /* every hit on the boss scores */
    if (part_hp[i] <= dmg) {
        destroy_part(i, TRUE);
        if (i == def->core) {
            state = BS_DYING;
            state_t = 0;
            bullets_cancel_all();
        }
    } else {
        part_hp[i] -= dmg;
    }
}

void boss_flash(u8 i)
{
    flash[i] = 3;
}

static void place(void)
{
    s16 x = boss_x >> 4, y = boss_y >> 4;
    for (u8 i = 0; i < def->n; i++) {
        part_px[i] = x + def->parts[i].ox;
        part_py[i] = y + def->parts[i].oy;
    }
    if (def->motion)
        script_place();
    if (def->hull)
        bg_layer_move(x - def->hull->w * 8, y - def->hull->h * 8);
    if (def->place)
        def->place();
}

/*
 * A chain's link, 32x32. Stretched out flat the chain is more than the 320
 * pixels of sprites the VDP draws on a line, and it would lose its tail. But
 * each link lies mostly under the next, at most 15 pixels along: there, the
 * columns that one covers are left out (more of them under the bigger head).
 */
static void draw_link(u8 i, s16 x, s16 y, u16 attr)
{
    s16 dx = (s16)(part_px[i + 1] - part_px[i]), dy = (s16)(part_py[i + 1] - part_py[i]);
    u8 cols = 4;
    if (dy >= -3 && dy <= 3) {
        u8 far = (u8)(dx < 0 ? -dx : dx);
        if (far >= 8 && far <= 16)
            cols = def->parts[i + 1].w > 32 ? 2 : 3;
    }
    if (dx < 0) { /* the next is on the left: the right columns show */
        x += (4 - cols) * 8;
        attr += (4 - cols) * 4;
    }
    if (x > PF_X - 32 && x < PF_X + PF_W && y > -32)
        spr_add(SG_BOSS, x, y, (u8)SPRITE_SIZE(cols, 4), attr);
}

/* The parts, the last on top as in MGF's list (which drew back to front). */
static void draw(void)
{
    const motion_t *m = def->motion;
    u8 chain0 = m ? m->chain_first : 0, chain_n = m ? m->chain_n : 0;
    u8 (*frame)(u8) = def->frame;
    u8 i = def->n;
    const part_t *p = def->parts + i;
    while (i) {
        i--;
        p--;
        if (p->kind == PK_HIDDEN)
            continue;
        if (part_dead[i] && p->kind == PK_TURRET)
            continue;
        s16 y = (s16)(part_py[i] - (p->h >> 1));
        u8 img = p->img, f = 0, pal = PAL_BOSS;
        if (part_dead[i] && boss_wreck_load(img)) {
            /* MGF's BOSS_WRECK palette: a wrecked copy of the art, in PAL1 or its own.
             * (Until it is loaded, a frame or so, the part looks whole.) */
            img++;
            pal = boss_wreck_pal;
        } else {
            if (flash[i]) {
                /* Big parts flash on alternate frames; full white is too much.
                 * MGF's all-white FLASH palette; PAL0's colours here. */
                if (--flash[i] & 1)
                    pal = PAL_FIRE;
            }
            if (p->kind == PK_TURRET)
                f = part_aim[i];
            if (frame)
                f = frame(i);
        }
        if (y <= -(s16)p->h || y >= PF_H)
            continue;
        s16 x = (s16)(PF_X + part_px[i] - (p->w >> 1));
        const layout_t *lay = boss_sheets[img]->lay;
        u16 vt = boss_part_vt[i];
        if (vt) {
            boss_frame_load(i, img, f);
        } else {
            vt = boss_vt[img];
            if (f)
                vt += f * lay->tiles;
        }
        vt |= (u16)(pal << TILE_ATTR_PALETTE_SFT);
        if ((u8)(i - chain0) < chain_n)
            draw_link(i, x, y, vt);
        else
            spr_put(SG_BOSS, x, y, lay, vt, p->opt & PART_HFLIP);
    }
}

volatile u8 boss_touch;

/* Is a part's art drawn at this game pixel? Its first frame stands for all:
 * they, and its wreck, have the same outline or nearly. */
static bool part_pixel(u8 i, s16 gx, s16 gy)
{
    const part_t *p = &def->parts[i];
    s16 x = (s16)(gx - part_px[i] + (p->w >> 1)), y = (s16)(gy - part_py[i] + (p->h >> 1));
    if (x < 0 || y < 0 || x >= p->w || y >= p->h || p->kind == PK_HIDDEN)
        return FALSE;
    if (p->opt & PART_HFLIP)
        x = (s16)(p->w - 1 - x);
    const sheet_t *sh = boss_sheets[p->img];
    const piece_t *q = sh->lay->p;
    for (u8 n = sh->lay->n; n; n--, q++) {
        s16 px = (s16)(x - q->dx), py = (s16)(y - q->dy);
        u8 w = (u8)((q->size >> 2) + 1), h = (u8)((q->size & 3) + 1); /* cells */
        if (px < 0 || py < 0 || px >= w * 8 || py >= h * 8)
            continue;
        u16 cell = (u16)(q->tile + (px >> 3) * h + (py >> 3)); /* down, then across */
        return (sh->tiles[cell * 8 + (py & 7)] >> (28 - ((px & 7) << 2))) & 15;
    }
    return FALSE;
}

/* Is the ship in the boss? */
static bool touching(void)
{
    s16 x = pl_x >> 4, y = pl_y >> 4;
    const part_t *p = def->parts;
    if (def->solid == SOLID_PARTS) {
        /* Its middle, in a part's hit box (the 7800's rule). */
        for (u8 i = 0; i < def->n; i++, p++) {
            s16 dx = (s16)(part_px[i] - x), dy = (s16)(part_py[i] - y);
            if (!part_dead[i] && dx < p->hw && -dx < p->hw && dy < p->hh && -dy < p->hh)
                return TRUE;
        }
        return FALSE;
    }
    /* Two points, SHIP_HALF either side of its middle: the gap between GAMMA
     * CORE and its wings is no place to hide. */
#define SHIP_HALF 4
    if (def->hull && (bg_layer_pixel((s16)(x - SHIP_HALF), y) || bg_layer_pixel((s16)(x + SHIP_HALF), y)))
        return TRUE;
    for (u8 i = 0; i < def->n; i++, p++) {
        if (part_dead[i] && ((p->opt & PART_LOOSE) || p->kind == PK_TURRET))
            continue; /* a wrecked turret isn't drawn */
        s16 dx = (s16)(part_px[i] - x), dy = (s16)(part_py[i] - y);
        s16 rx = (s16)((p->w >> 1) + SHIP_HALF), ry = (s16)(p->h >> 1);
        if (dx > rx || -dx > rx || dy > ry || -dy > ry)
            continue;
        if (part_pixel(i, (s16)(x - SHIP_HALF), y) || part_pixel(i, (s16)(x + SHIP_HALF), y))
            return TRUE;
    }
    return FALSE;
}

void boss_update(void)
{
    if (state == BS_OFF || state == BS_DONE)
        return;
    boss_t++;
    state_t++;

    switch (state) {
    case BS_ENTER:
        if (def->enter ? def->enter() : script_enter()) {
            state = BS_FIGHT;
            state_t = 0;
            boss_fight_t = 0xFFFF; /* 0 on the first fight frame */
        }
        break;
    case BS_FIGHT:
        boss_fight_t++;
        if (def->fight)
            def->fight();
        else
            boss_script_fight();
        send_escorts();
        if (state_t > boss_limit) {
            state = BS_ESCAPE;
            boss_escaped = TRUE;
            bullets_cancel_all();
        }
        break;
    case BS_DYING:
        /* Chain of explosions across the whole boss, then the big one. */
        if ((state_t & 5) == 0) {
            u8 i = (u8)(rng8() % def->n);
            fx_explode(part_px[i] + (s8)((rng8() & 31) - 16), part_py[i] + (s8)((rng8() & 31) - 16),
                       rng8() & 1);
            if ((state_t & 15) == 0)
                sfx_enemy(SFX_BIG_EXPLODE, SFX_PRI_TOP);
        }
        boss_y += 4;
        if (def->hull) {
            /* Left behind as it burns, cratering from end to end. */
            const hull_t *h = def->hull;
            boss_y += 20;
            if ((state_t & 7) == 0) {
                u8 c = (u8)(1 + rng8() % (h->w - 2)), r = (u8)(rng8() % h->h);
                if (bg_layer_at(c, r)) /* not where the hull has a hole */
                    bg_layer_tile(c, r, h->crater);
                fx_explode((boss_x >> 4) - h->w * 8 + c * 16 + 8, (boss_y >> 4) - h->h * 8 + r * 16 + 8, 1);
            }
        }
        if (def->dying)
            def->dying();
        if (state_t > 150) {
            for (u8 i = 0; i < def->n; i++)
                destroy_part(i, FALSE);
            finish();
            state = BS_DONE;
            return;
        }
        break;
    case BS_ESCAPE:
        boss_y -= 24;
        if (boss_y < Q4(-240)) {
            finish();
            state = BS_DONE;
            return;
        }
        break;
    }

    place();
    if (state == BS_FIGHT) {
        const part_t *p = def->parts;
        for (u8 i = 0, n = def->n; i < n; i++, p++) {
            if (!part_dead[i]) {
                u8 t = tgt_n;
                tgt_add(part_px[i], part_py[i], p->hw, p->hh, (u8)(TGT_BOSS + i));
                if ((part_shut[i] || (p->opt & PART_HYPER)) && tgt_n != t)
                    tgt[t].shut = TRUE;
            }
        }
    }
    /* A flying boss is solid as it comes in, too. Not as it burns or leaves. */
    boss_touch = def->solid && pl_state == PL_ALIVE &&
                 (state == BS_FIGHT || (state == BS_ENTER && def->solid == SOLID_ART)) && touching();
    if (boss_touch)
        player_hit();
    draw();
}

void boss_hud(bool force)
{
    if (state == BS_OFF) {
        return;
    }
    /* Right panel, below the lives: the boss's portrait and name, how much
     * of it is destroyed, and its core's health. */
    static bool shown_shut;
    bool shut = part_shut[def->core];
    if (shut != shown_shut) {
        shown_shut = shut; /* opened: its label and bar light up */
        force = TRUE;
    }
    if (force || shown_pct == 0xFF) {
        hud_gfx(33, 14, boss_portrait_vt, 2, 2, PAL_BOSS);
        hud_text(36, 14, "BOSS", HC_RED, HC_PANEL);
        hud_text(33, 16, "DESTROY", HC_GRAY, HC_PANEL);
        hud_text(33, 19, "      ", HC_GRAY, HC_PANEL);
        hud_text(33, 19, shut ? "SHUT" : def->core_label, HC_GRAY, HC_PANEL);
    }
    if (boss_destruction != shown_pct || force) {
        shown_pct = boss_destruction;
        hud_u16(33, 17, boss_destruction, 3, boss_destruction >= 100 ? HC_YELLOW : HC_WHITE, HC_PANEL);
        hud_text(36, 17, "%", HC_GRAY, HC_PANEL);
    }
    /* The bar only when the core's hit points change: the divide is too
     * dear for every frame on the 68000. */
    static u16 last_hp = 0xFFFF;
    u8 c = def->core;
    if (part_hp[c] == last_hp && !force && shown_hp != 0xFF)
        return;
    last_hp = part_hp[c];
    u8 h = (u8)(((u32)part_hp[c] * 14) / def->parts[c].hp);
    if (h != shown_hp || force) {
        shown_hp = h;
        hud_bar(33, 20, 7, h, shut ? HC_GRAY : HC_RED);
    }
}
