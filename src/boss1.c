#include "boss.h"
#include "bosses.h"
#include "bullets.h"
#include "game.h"
#include "player.h"
#include "sfx.h"
#include "util.h"
#include "gen/stage1.h"

/*
 * Stage 1: GAMMA CORE. A fortress-ship of eight parts: the core, two
 * wings carrying two turrets each, and a belly cannon. Every third spell of
 * 256 frames it swoops down on the ship and back up, as AtariGammaForce's,
 * and kills on contact: go round it, or through the gaps beside the core.
 */

enum
{
    BP_CANNON,
    BP_WING_L,
    BP_WING_R,
    BP_CORE,
    BP_TUR0,
    BP_TUR1,
    BP_TUR2,
    BP_TUR3,
    BP_N
};

#define IMG(name) B1_##name /* the art's index in stage 1's boss art */

static const part_t parts[BP_N] = {
    [BP_CANNON] = {0, 44, 32, 32, 12, 10, 150, 12, IMG(BOSS_CANNON), 0, PK_SPRITE, NO_PARENT, 2000},
    [BP_WING_L] = {-48, -4, 32, 64, 13, 28, 180, 15, IMG(BOSS_WING), 0, PK_SPRITE, NO_PARENT, 2000},
    [BP_WING_R] = {48, -4, 32, 64, 13, 28, 180, 15, IMG(BOSS_WING), PART_HFLIP, PK_SPRITE, NO_PARENT, 2000},
    [BP_CORE] = {0, 0, 64, 64, 17, 17, 450, 30, IMG(BOSS_CORE), 0, PK_SPRITE, NO_PARENT, 10000},
    [BP_TUR0] = {-48, -16, 16, 16, 7, 7, 60, 7, IMG(BOSS_TURRET), 0, PK_TURRET, BP_WING_L, 2000},
    [BP_TUR1] = {-48, 6, 16, 16, 7, 7, 60, 7, IMG(BOSS_TURRET), 0, PK_TURRET, BP_WING_L, 2000},
    [BP_TUR2] = {47, -16, 16, 16, 7, 7, 60, 7, IMG(BOSS_TURRET), 0, PK_TURRET, BP_WING_R, 2000},
    [BP_TUR3] = {47, 6, 16, 16, 7, 7, 60, 7, IMG(BOSS_TURRET), 0, PK_TURRET, BP_WING_R, 2000},
};

static u8 spin, spell, dive;
static u8 burst, burst_part; /* concentrated fire: steps left, one every 4 frames; and who fires */
static s16 dive_x; /* pixels: where the ship was as the swoop began */

/* Half the swoop in pixels: the cannon reaches the ship's row at the bottom,
 * or the core does once the cannon is gone. (The 7800's went 72 down.) */
#define DIVE 45
#define DIVE_CORE 60
#define DIVE_X0 58 /* the nearest its middle goes to a side */

static void start(void)
{
    spin = spell = dive = burst = 0;
}

static bool enter(void)
{
    boss_y += 16;
    return boss_y >= Q4(66);
}

/*
 * Concentrated fire, AtariGammaForce's: twice a spell the part nearest the
 * ship across flashes for half a second, then fires six fast aimed shots, pink
 * and blue in turn. Not in a spell with a swoop: that is point-blank.
 */
#define BURST_FLASHES 8
#define BURST_SHOTS 6

static void concentrate(u16 t)
{
    if ((t & 127) == 96 && !dive) {
        u8 best = 255;
        for (u8 i = 0; i < BP_N; i++) {
            s16 d = (s16)(part_px[i] - (pl_x >> 4));
            if (d < 0)
                d = (s16)-d;
            if (!part_dead[i] && d < best) {
                best = (u8)d;
                burst_part = i;
                burst = BURST_FLASHES + BURST_SHOTS;
            }
        }
    }
    if (!burst || (t & 3))
        return;
    u8 i = burst_part;
    if (part_dead[i]) {
        burst = 0;
        return;
    }
    if (burst-- > BURST_SHOTS) {
        boss_flash(i);
        return;
    }
    /* From the end of a wing or the cannon, the middle of the rest. */
    s16 x = part_px[i], y = (s16)(part_py[i] + (i == BP_WING_L || i == BP_WING_R ? 28 : i == BP_CANNON ? 14 : 0));
    bullet_fire(x, y, angle_to((pl_x >> 4) - x, (pl_y >> 4) - y), 38, (burst & 1) ? BK_PINK : BK_BLUE);
    if (burst == BURST_SHOTS - 1)
        sfx_enemy(SFX_ENEMY_FIRE, SFX_PRI_EVENT);
}

static void attack(void)
{
    if (pl_state != PL_ALIVE)
        return;
    u16 t = boss_t;
    s16 px = pl_x >> 4, py = pl_y >> 4;
    concentrate(boss_fight_t);

    /* Turrets: aimed blue shots, staggered. */
    for (u8 i = BP_TUR0; i <= BP_TUR3; i++) {
        if (part_dead[i])
            continue;
        u8 a = boss_aim(i);
        if ((u8)(t + i * 17) % 64 == 0)
            bullet_fire(part_px[i], part_py[i], a, 30, BK_BLUE);
    }
    /* Wings: pink fans, alternating sides. */
    if (!part_dead[BP_WING_L] && t % 100 == 0)
        bullet_fan(part_px[BP_WING_L], part_py[BP_WING_L] + 28, ANG_DOWN + 8, 28, BK_PINK, 5, 12);
    if (!part_dead[BP_WING_R] && t % 100 == 50)
        bullet_fan(part_px[BP_WING_R], part_py[BP_WING_R] + 28, ANG_DOWN - 8, 28, BK_PINK, 5, 12);
    /* Cannon: charges, then lobs big pink orbs. Absorb them with the sword! */
    if (!part_dead[BP_CANNON] && t % 180 == 0) {
        s16 x = part_px[BP_CANNON], y = part_py[BP_CANNON] + 14;
        bullet_fan(x, y, angle_to(px - x, py - y), 22, BK_PINK_BIG, 3, 18);
        sfx_enemy(SFX_ENEMY_FIRE, SFX_PRI_EVENT);
    }
    /* Core: spirals once it is exposed, or once time drags on. */
    u8 wings = (u8)(part_dead[BP_WING_L] + part_dead[BP_WING_R]);
    bool angry = part_hp[BP_CORE] < parts[BP_CORE].hp / 2;
    if (wings || t > 1500 || angry) {
        u8 rate = angry ? 4 : 6;
        s16 x = part_px[BP_CORE], y = part_py[BP_CORE];
        if (t % rate == 0) {
            bullet_fire(x, y + 4, spin, 24, (t & 8) ? BK_PINK : BK_BLUE);
            bullet_fire(x, y + 4, (u8)(spin + 128), 24, (t & 8) ? BK_BLUE : BK_PINK);
            if (wings == 2)
                bullet_fire(x, y + 4, (u8)(spin + 64), 22, BK_PINK);
            spin += 11;
        }
        if (angry && t % 90 == 45) {
            bullet_volley(x, y, (u8)(t & 15), 20, BK_BLUE, BK_BLUE, 12, 21);
        }
    }
}

static void fight(void)
{
    u16 t = boss_fight_t;
    boss_x = Q4(PF_W / 2) + (s16)(((s16)SIN8((u8)(t >> 1)) * 20) >> 3);
    boss_y = Q4(66) + (s16)(((s16)SIN8((u8)(t >> 2)) * 6) >> 3);
    /* Settled for the whole spell as it begins. */
    if ((u8)t == 0) {
        if (++spell > 3)
            spell = 1;
        dive = spell < 3 ? 0 : part_dead[BP_CANNON] ? DIVE_CORE : DIVE;
        if (dive) {
            sfx_enemy(SFX_WARNING, SFX_PRI_EVENT);
            dive_x = pl_x >> 4;
            if (dive_x < DIVE_X0)
                dive_x = DIVE_X0;
            if (dive_x > PF_W - DIVE_X0)
                dive_x = PF_W - DIVE_X0;
        }
    }
    if (dive) {
        /* Over to the ship's column as it comes down, and back as it goes up
         * (the 7800's only sways: a ship in the middle was often missed). */
        s16 k = (s16)(127 - COS8((u8)t));
        boss_x += (s16)(((dive_x - (boss_x >> 4)) * k) >> 4);
        boss_y += (s16)((k * dive) >> 3);
    }
    attack();
}

static u8 frame(u8 i)
{
    if (i == BP_CANNON)
        return (!part_dead[i] && boss_t % 180 > 140 && (boss_t & 8)) ? 1 : 0;
    return i >= BP_TUR0 ? part_aim[i] : 0;
}

const boss_def_t boss1 = {
    .core_label = "CORE",
    .parts = parts,
    .n = BP_N,
    .core = BP_CORE,
    .time_limit = BOSS_TIME,
    .solid = TRUE, /* or the swoop would be no threat */
    .start = start,
    .enter = enter,
    .fight = fight,
    .frame = frame,
};
