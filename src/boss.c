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
u8 part_aim[BOSS_PARTS_MAX];
u8 boss_destruction;
bool boss_escaped;

static const boss_def_t *def;

/* ---- scripted bosses ---------------------------------------------- */

static u8 orbit, spin[16];
/* The center's path over the last TRAIL frames, for chains: x as is,
 * y + 64 so the entry from above the screen fits in a byte. */
#define TRAIL 128
static u8 trail_x[TRAIL], trail_y[TRAIL];
static u8 trail_i;

static bool core_angry(void)
{
    return part_hp[def->core] < def->parts[def->core].hp / 2;
}

static bool script_enter(void)
{
    boss_y += def->motion->enter_speed;
    return boss_y >= Q4(def->motion->y);
}

static void script_attack(void)
{
    u16 t = boss_t;
    bool angry = core_angry();
    for (u8 k = 0; k < def->n_patterns; k++) {
        const pattern_t *p = &def->patterns[k];
        u8 i = p->part;
        if (part_dead[i] || (u8)(t % p->period) != p->phase)
            continue;
        if ((p->when == WHEN_ANGRY && !angry) || (p->when == WHEN_DEAD && !part_dead[p->arg]) ||
            (p->when == WHEN_LATE && !angry && t < 3600))
            continue;
        s16 x = part_px[i], y = part_py[i];
        if (y < 0 || y >= PF_H)
            continue;
        u8 a;
        switch (p->kind) {
        case PT_AIM:
        case PT_DOWN:
            a = p->kind == PT_AIM ? angle_to((pl_x >> 4) - x, (pl_y >> 4) - y) : ANG_DOWN;
            bullet_fan(x, y, a, p->speed, p->bullet, p->count, p->step);
            break;
        case PT_RING:
        case PT_SPIRAL: {
            u8 s = spin[k & 15];
            u8 gap = (u8)(256 / p->count);
            bullet_volley(x, y, s, p->speed, p->bullet, p->bullet, p->count, gap);
            spin[k & 15] = (u8)(s + p->step);
            break;
        }
        case PT_SPAWN:
            enemy_spawn(p->arg, p->step, x, y, 0);
            break;
        }
        if (p->count >= 5)
            sfx_enemy(SFX_ENEMY_FIRE, SFX_PRI_FIRE);
    }
}

static void script_fight(void)
{
    const motion_t *m = def->motion;
    u16 t = boss_fight_t;
    boss_x = Q4(PF_W / 2) + (s16)(((s16)SIN8((u8)(t >> m->rate_x)) * m->amp_x) >> 3);
    boss_y = Q4(m->y) + (s16)(((s16)SIN8((u8)(t >> m->rate_y)) * m->amp_y) >> 3);
    /* Turrets track the player. */
    for (u8 i = 0; i < def->n; i++)
        if (def->parts[i].kind == PK_TURRET && !part_dead[i])
            boss_aim(i);
    if (pl_state == PL_ALIVE)
        script_attack();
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
        trail_x[trail_i] = (u8)(boss_x >> 4);
        trail_y[trail_i] = (u8)((boss_y >> 4) + 64);
        u8 last = (u8)(m->chain_first + m->chain_n - 1);
        for (u8 k = 0; k < m->chain_n; k++) {
            u8 j = (u8)((trail_i - (k + 1) * m->chain_gap) & (TRAIL - 1));
            part_px[last - k] = trail_x[j];
            part_py[last - k] = (s16)trail_y[j] - 64;
        }
    }
}
static u8 state;
static u16 state_t;
static u8 flash[BOSS_PARTS_MAX];
static u8 shown_pct = 0xFF, shown_hp = 0xFF;

static void finish(void)
{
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
        part_dead[i] = FALSE;
        part_aim[i] = 0;
        (void)p;
    }
    orbit = 0;
    for (u8 k = 0; k < 16; k++)
        spin[k] = 0;
    for (u8 k = 0; k < TRAIL; k++) {
        trail_x[k] = (u8)(boss_x >> 4);
        trail_y[k] = (u8)((boss_y >> 4) + 64);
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
    /* MGF cratered the hull of a boss with a hull_t here (stages 5-9). */
    if (def->destroyed)
        def->destroyed(i);
    /* Parts mounted on this one go with it. */
    for (u8 k = 0; k < def->n; k++)
        if (def->parts[k].parent == i)
            destroy_part(k, scored);
}

void boss_damage(u8 i, u8 dmg)
{
    if (state != BS_FIGHT || i >= def->n || part_dead[i])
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

static void place(void)
{
    s16 x = boss_x >> 4, y = boss_y >> 4;
    for (u8 i = 0; i < def->n; i++) {
        part_px[i] = x + def->parts[i].ox;
        part_py[i] = y + def->parts[i].oy;
    }
    if (def->motion)
        script_place();
    if (def->place)
        def->place();
}

/* The parts, the last on top as in MGF's list (which drew back to front). */
static void draw(void)
{
    for (u8 j = def->n; j-- > 0;) {
        u8 i = j;
        const part_t *p = &def->parts[i];
        if (p->kind == PK_HIDDEN)
            continue;
        if (part_dead[i] && p->kind == PK_TURRET)
            continue;
        s16 x = PF_X + part_px[i] - (p->w >> 1), y = part_py[i] - (p->h >> 1);
        u8 img = p->img, f = 0, pal = PAL_BOSS;
        if (part_dead[i] && boss_wreck_load(img)) {
            /* MGF's BOSS_WRECK palette: a wrecked copy of the art in PAL1.
             * (Until it is loaded, a frame or so, the part looks whole.) */
            img++;
            pal = PAL_ENEMY;
        } else {
            if (flash[i]) {
                /* Big parts flash on alternate frames; full white is too much.
                 * MGF's all-white FLASH palette; PAL0's colours here. */
                if (--flash[i] & 1)
                    pal = PAL_FIRE;
            }
            if (p->kind == PK_TURRET)
                f = part_aim[i];
            if (def->frame)
                f = def->frame(i);
        }
        const layout_t *lay = boss_sheets[img]->lay;
        if (y <= -(s16)p->h || y >= PF_H)
            continue;
        u16 vt = boss_part_vt[i];
        if (vt)
            boss_frame_load(i, img, f);
        else
            vt = (u16)(boss_vt[img] + f * lay->tiles);
        spr_put(SG_BOSS, x, y, lay, TILE_ATTR_FULL(pal, FALSE, FALSE, FALSE, vt),
                p->opt & PART_HFLIP);
    }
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
            script_fight();
        if (state_t > def->time_limit) {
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
        /* MGF left a hull_t boss's hull behind here, cratering it (stages 5-9). */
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
        for (u8 i = 0; i < def->n; i++) {
            if (!part_dead[i])
                tgt_add(part_px[i], part_py[i], def->parts[i].hw, def->parts[i].hh, (u8)(TGT_BOSS + i));
        }
    }
    draw();
}

void boss_hud(bool force)
{
    if (state == BS_OFF) {
        return;
    }
    /* Right panel, below the lives: the boss's portrait and name, how much
     * of it is destroyed, and its core's health. */
    if (force || shown_pct == 0xFF) {
        hud_gfx(33, 14, boss_portrait_vt, 2, 2, PAL_BOSS);
        hud_text(36, 14, "BOSS", HC_RED, HC_PANEL);
        hud_text(33, 16, "DESTROY", HC_GRAY, HC_PANEL);
        hud_text(33, 19, def->core_label, HC_GRAY, HC_PANEL);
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
        hud_bar(33, 20, 7, h, HC_RED);
    }
}
