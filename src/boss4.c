#include "boss.h"
#include "bosses.h"
#include "bullets.h"
#include "game.h"
#include "gen/stage4.h"
#include "player.h"
#include "util.h"

/*
 * Stage 4: DUNE WYRM. A sandworm whose head winds a figure of eight while
 * nine armoured segments and a tail follow its path. The head is the core;
 * every segment can be shot off.
 *
 * It moves as AtariGammaForce's does (boss4.bas): the figure of eight goes
 * all the way down to where the ship flies, and it is solid, so the bottom
 * of the screen is no place to stay. As 3, then 6, then 9 of its tail and
 * segments fall it gives chase for 4 seconds, a little slower than the
 * ship, then flies back to where its path has got to and goes on along it.
 * The body follows the head's trail through all of it.
 */

enum
{
    BP_TAIL, /* the end of the chain */
    BP_SEG0, /* ...nine segments, BP_SEG0 + 8 nearest the head */
    BP_HEAD = BP_SEG0 + 9,
    BP_N
};

#define IMG(name) B4_##name /* the art's index in stage 4's boss art */
#define SEG {0, 0, 32, 32, 11, 11, 70, 7, IMG(BOSS_SEG), 0, PK_SPRITE, NO_PARENT, 1500}

static const part_t parts[BP_N] = {
    [BP_TAIL] = {0, 0, 32, 32, 10, 12, 120, 12, IMG(BOSS_TAIL), 0, PK_SPRITE, NO_PARENT, 3000},
    SEG, SEG, SEG, SEG, SEG, SEG, SEG, SEG, SEG,
    [BP_HEAD] = {0, 0, 48, 48, 17, 17, 600, 25, IMG(BOSS_HEAD), 0, PK_SPRITE, NO_PARENT, 10000},
};

/* The path, in pixels: the head's middle from 36 to 200, its bottom at the
 * foot of the screen. */
#define PATH_Y 118
#define PATH_AX 62
#define PATH_AY 82

static const motion_t motion = {
    .enter_speed = 16,
    .y = PATH_Y, /* the path starts where the entry ends */
    .chain_first = BP_TAIL,
    .chain_n = 10,
    .chain_gap = 10,
};

#define B(n) (BP_SEG0 + (n))
/* The last two are the 7800's thinner ones: MGF's (a three-armed spiral every
 * 6 frames, a ring of 16) filled all 64 bullet slots. */
static const pattern_t patterns[] = {
    /* part, kind, bullet, speed, period, phase, count, step, when, arg */
    {BP_HEAD, PT_DOWN, BK_PINK, 26, 80, 0, 5, 12, WHEN_ALWAYS, 0},
    {BP_HEAD, PT_AIM, BK_BLUE_BIG, 22, 120, 60, 3, 16, WHEN_ALWAYS, 0},
    {B(1), PT_AIM, BK_BLUE, 28, 100, 0, 1, 0, WHEN_ALWAYS, 0},
    {B(3), PT_AIM, BK_BLUE, 28, 100, 25, 1, 0, WHEN_ALWAYS, 0},
    {B(5), PT_AIM, BK_BLUE, 28, 100, 50, 1, 0, WHEN_ALWAYS, 0},
    {B(7), PT_AIM, BK_BLUE, 28, 100, 75, 1, 0, WHEN_ALWAYS, 0},
    {BP_TAIL, PT_RING, BK_PINK, 20, 90, 45, 10, 9, WHEN_ALWAYS, 0},
    {BP_HEAD, PT_SPIRAL, BK_PINK, 24, 8, 0, 2, 11, WHEN_ANGRY, 0},
    {BP_HEAD, PT_RING, BK_BLUE, 22, 70, 35, 10, 5, WHEN_LATE, 0},
};

enum
{
    M_PATH,
    M_CHASE,
    M_BACK, /* flying back to the path */
};
volatile u8 wyrm_mode; /* M_; volatile for the play scripts */
static u8 heading, chase_t, next_chase;

#define CHASE_FRAMES 240
#define CHASE_SPEED 22 /* Q4: the ship does 24 firing, 32 not, 18 with the sword out */
#define BACK_SPEED 40  /* faster than the path ever runs */
#define CHASE_TURN 2   /* the most its heading turns in a frame */

static void start(void)
{
    wyrm_mode = M_PATH;
    next_chase = 3;
}

static s16 abs16(s16 v)
{
    return v < 0 ? (s16)-v : v;
}

static void go(u8 speed)
{
    boss_x += (s16)(((s16)COS8(heading) * speed) >> 7);
    boss_y += (s16)(((s16)SIN8(heading) * speed) >> 7);
    if (boss_x < Q4(24))
        boss_x = Q4(24);
    if (boss_x > Q4(PF_W - 24))
        boss_x = Q4(PF_W - 24);
    if (boss_y < Q4(PATH_Y - PATH_AY))
        boss_y = Q4(PATH_Y - PATH_AY);
    if (boss_y > Q4(PATH_Y + PATH_AY))
        boss_y = Q4(PATH_Y + PATH_AY);
}

static void fight(void)
{
    u16 t = boss_fight_t;
    /* The path's point now. The middle of two steps of the slow sine, or it
     * would move down 2 pixels every other frame. */
    s16 path_x = (s16)(Q4(PF_W / 2) + (((s16)SIN8((u8)t) * PATH_AX) >> 3));
    s16 path_y = (s16)(Q4(PATH_Y) + ((((s16)SIN8((u8)(t >> 1)) + SIN8((u8)((t + 1) >> 1))) * (PATH_AY / 2)) >> 3));

    if (wyrm_mode == M_PATH) {
        u8 down = 0;
        for (u8 i = BP_TAIL; i < BP_HEAD; i++)
            down += part_dead[i];
        if (down >= next_chase && pl_state == PL_ALIVE) {
            next_chase += 3;
            wyrm_mode = M_CHASE;
            chase_t = CHASE_FRAMES;
            heading = angle_to((pl_x - boss_x) >> 4, (pl_y - boss_y) >> 4);
        }
    }
    if (wyrm_mode == M_CHASE) {
        s16 dx = (s16)((pl_x - boss_x) >> 4), dy = (s16)((pl_y - boss_y) >> 4);
        /* Close to the ship it holds its heading: it lunges on past and
         * swings back, rather than coiling round it. */
        if (abs16(dx) + abs16(dy) >= 60) {
            s8 turn = (s8)(angle_to(dx, dy) - heading);
            if (turn > CHASE_TURN)
                turn = CHASE_TURN;
            else if (turn < -CHASE_TURN)
                turn = -CHASE_TURN;
            heading = (u8)(heading + turn);
        }
        go(CHASE_SPEED);
        if (--chase_t == 0 || pl_state != PL_ALIVE)
            wyrm_mode = M_BACK;
    } else if (wyrm_mode == M_BACK) {
        s16 dx = (s16)((path_x - boss_x) >> 4), dy = (s16)((path_y - boss_y) >> 4);
        if (abs16(dx) <= 3 && abs16(dy) <= 3) {
            wyrm_mode = M_PATH;
        } else {
            heading = angle_to(dx, dy);
            go(BACK_SPEED);
        }
    }
    if (wyrm_mode == M_PATH) {
        boss_x = path_x;
        boss_y = path_y;
    }
    if (pl_state == PL_ALIVE)
        boss_script_attack();
}

/* The segments' two plates take turns down the body. */
static u8 frame(u8 i)
{
    return i >= BP_SEG0 && i < BP_HEAD ? i & 1 : 0;
}

const boss_def_t boss4 = {
    .core_label = "HEAD",
    .parts = parts,
    .n = BP_N,
    .core = BP_HEAD,
    .time_limit = BOSS_TIME,
    .start = start,
    .fight = fight,
    .frame = frame,
    .bullet_cap = 36, /* LEVIATHAN's */
    .solid = SOLID_PARTS,
    .motion = &motion,
    .patterns = patterns,
    .n_patterns = sizeof(patterns) / sizeof(patterns[0]),
};
