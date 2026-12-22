#include "boss.h"
#include "bosses.h"
#include "bullets.h"
#include "game.h"
#include "player.h"
#include "sfx.h"
#include "util.h"
#include "gen/stage2.h"

/*
 * Stage 2: SPIRE WARDEN. A defence core with three pods orbiting it, a twin
 * cannon slung beneath and two shoulder turrets. The pods spin faster as
 * they fall. The core is shut until all three are gone, as AtariGammaForce's
 * ("break the Warden's shield pods", says Dr. Thorne). The turrets sit atop
 * the core, which stops shots from below: they are for the sword, up close,
 * or the Hyper Sword's beam, and for whoever wants the 100%.
 */

enum
{
    BP_CANNON,
    BP_CORE,
    BP_POD0,
    BP_POD1,
    BP_POD2,
    BP_TUR_L,
    BP_TUR_R,
    BP_N
};

#define IMG(name) B2_##name /* the art's index in stage 2's boss art */

static const part_t parts[BP_N] = {
    [BP_CANNON] = {0, 42, 32, 32, 11, 10, 160, 20, IMG(BOSS_CANNON), 0, PK_SPRITE, NO_PARENT, 2000},
    [BP_CORE] = {0, 0, 64, 64, 18, 18, 500, 30, IMG(BOSS_CORE), 0, PK_SPRITE, NO_PARENT, 10000},
    [BP_POD0] = {0, 0, 32, 32, 11, 11, 120, 12, IMG(BOSS_POD), PART_LOOSE, PK_SPRITE, NO_PARENT, 2000},
    [BP_POD1] = {0, 0, 32, 32, 11, 11, 120, 12, IMG(BOSS_POD), PART_LOOSE, PK_SPRITE, NO_PARENT, 2000},
    [BP_POD2] = {0, 0, 32, 32, 11, 11, 120, 12, IMG(BOSS_POD), PART_LOOSE, PK_SPRITE, NO_PARENT, 2000},
    [BP_TUR_L] = {-11, -30, 16, 16, 7, 7, 100, 7, IMG(BOSS_TURRET), 0, PK_TURRET, NO_PARENT, 2000},
    [BP_TUR_R] = {11, -30, 16, 16, 7, 7, 100, 7, IMG(BOSS_TURRET), 0, PK_TURRET, NO_PARENT, 2000},
};

static u8 orbit, spin, sweep_t;
static s8 sweep_dir;

static u8 pods_dead(void)
{
    return (u8)(part_dead[BP_POD0] + part_dead[BP_POD1] + part_dead[BP_POD2]);
}

static void start(void)
{
    orbit = spin = sweep_t = 0;
    sweep_dir = 1;
}

static bool enter(void)
{
    orbit += 2;
    boss_y += 14;
    return boss_y >= Q4(72);
}

static void attack(void)
{
    if (pl_state != PL_ALIVE)
        return;
    u16 t = boss_t;
    bool angry = part_hp[BP_CORE] < parts[BP_CORE].hp / 2;

    /* Pods: aimed pink triplets, one pod after another. */
    u8 rate = angry ? 60 : 90;
    for (u8 i = BP_POD0; i <= BP_POD2; i++) {
        if (part_dead[i])
            continue;
        if ((u16)(t + (i - BP_POD0) * 30) % rate == 0) {
            s16 x = part_px[i], y = part_py[i];
            bullet_fan(x, y, angle_to((pl_x >> 4) - x, (pl_y >> 4) - y), 30, BK_PINK, 3, 12);
        }
    }
    /* The turrets atop it: aimed blue shots. */
    for (u8 i = BP_TUR_L; i <= BP_TUR_R; i++) {
        if (part_dead[i])
            continue;
        u8 a = boss_aim(i);
        if ((u8)(t + i * 35) % 70 == 0)
            bullet_fire(part_px[i], part_py[i], a, 32, BK_BLUE);
    }
    /* Cannon: charges, then sweeps a stream of needles across the screen. */
    if (!part_dead[BP_CANNON]) {
        u8 c = (u8)(t % 200);
        if (c == 0) {
            sweep_t = 48;
            sweep_dir = (s8)-sweep_dir;
            sfx_enemy(SFX_ENEMY_FIRE, SFX_PRI_EVENT);
        }
        if (sweep_t) {
            sweep_t--;
            if ((sweep_t & 3) == 0) {
                s8 off = (s8)((s8)(24 - sweep_t) * sweep_dir);
                u8 a = (u8)(ANG_DOWN + off);
                bullet_fire(part_px[BP_CANNON] - 5, part_py[BP_CANNON] + 14, a, 40, BK_NEEDLE);
                bullet_fire(part_px[BP_CANNON] + 5, part_py[BP_CANNON] + 14, a, 40, BK_NEEDLE);
            }
        }
    }
    /* Core: spinning rings once it is exposed or the fight drags on. */
    if (pods_dead() >= 2 || t > 1500 || angry) {
        if (t % (angry ? 36 : 50) == 0) {
            s16 x = part_px[BP_CORE], y = part_py[BP_CORE];
            bullet_volley(x, y, spin, 22, BK_BLUE, BK_PINK, 16, 16);
            spin += 7;
        }
        if (angry && t % 120 == 60) {
            s16 x = part_px[BP_CORE], y = part_py[BP_CORE] + 10;
            bullet_fan(x, y, angle_to((pl_x >> 4) - x, (pl_y >> 4) - y), 20, BK_PINK_BIG, 3, 20);
        }
    }
}

static void fight(void)
{
    u16 t = boss_fight_t;
    boss_x = Q4(PF_W / 2) + (s16)(((s16)SIN8((u8)(t >> 1)) * 24) >> 3);
    boss_y = Q4(72) + (s16)(((s16)SIN8((u8)(t >> 2)) * 8) >> 3);
    orbit += (u8)(1 + pods_dead());
    attack();
}

/* The pods circle the core on a flattened orbit, a third of a turn apart. */
static void place(void)
{
    s16 cx = part_px[BP_CORE], cy = part_py[BP_CORE];
    for (u8 k = 0; k < 3; k++) {
        u8 a = (u8)(orbit + k * 85);
        part_px[BP_POD0 + k] = cx + (s16)(((s16)COS8(a) * 58) >> 7);
        part_py[BP_POD0 + k] = cy + (s16)(((s16)SIN8(a) * 40) >> 7);
    }
}

static u8 frame(u8 i)
{
    if (i >= BP_POD0 && i <= BP_POD2)
        return ((boss_t >> 3) + i) & 1;
    if (i == BP_CORE)
        return part_shut[i]; /* 1: its eye closed (import_mgf.py's warden_shut) */
    if (i == BP_CANNON)
        return boss_t % 200 > 170 && (boss_t & 4) ? 1 : 0;
    return i >= BP_TUR_L ? part_aim[i] : 0;
}

const boss_def_t boss2 = {
    .core_label = "CORE",
    .parts = parts,
    .n = BP_N,
    .core = BP_CORE,
    .time_limit = BOSS_TIME,
    .solid = SOLID_ART,
    .guard_first = BP_POD0, /* not in MGF: the 7800's */
    .guard_n = 3,
    .start = start,
    .enter = enter,
    .fight = fight,
    .place = place,
    .frame = frame,
};
