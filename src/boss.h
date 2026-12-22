#ifndef BOSS_H
#define BOSS_H
#include <genesis.h>
#include "sprites.h"

/*
 * A boss is a set of parts, each with its own hit points. Shooting a part
 * off adds its weight to the destruction percentage; destroying the core
 * ends the fight. Take everything else apart first for 100%.
 *
 * boss.c runs what every boss shares (entry, damage, wrecks, dying,
 * escaping on the time limit, the HUD). A boss_def_t gives the parts and
 * the hooks that make each boss its own. (MGF's boss.h.)
 */

typedef struct boss_def boss_def_t;

#define BOSS_PARTS_MAX 16 /* MGF's SPR_BOSS_N */
#define NO_PARENT 0xFF
/* Four minutes at least before a boss escapes: that is there to stop a
 * player from camping for points, not to be a challenge. (MGF: 90 seconds
 * to 2 minutes.) */
#define BOSS_TIME 14400
#define NO_SOCKET 0xFF

enum
{
    PK_SPRITE, /* a sprite, drawn wrecked once destroyed */
    PK_TURRET, /* a sprite with 8 aim frames, hidden once destroyed */
    PK_HIDDEN, /* no sprite of its own: drawn in the boss's tile layer */
};

/* part_t.opt: MGF's MODE5_HFLIP. */
#define PART_HFLIP 1
/* An animated PK_SPRITE with a sheet to itself, or a small turret, that keeps
 * only the frame it shows in VRAM, as the big guns do: for a boss that won't
 * fit otherwise. */
#define PART_STREAM 2
/* Only the Hyper Sword hurts it (GAMMA PRIME's nodes). */
#define PART_HYPER 4
/* It circles the boss, joined to nothing: once destroyed, a SOLID_ART boss's
 * can be flown over. */
#define PART_LOOSE 8

/* boss_def_t.solid: what of the boss destroys a ship that flies into it. */
enum
{
    SOLID_NO,    /* nothing: it is on the ground (or the sea), the ship above it */
    SOLID_PARTS, /* the hit boxes of the parts still standing, as on the Atari 7800 */
    SOLID_ART,   /* it flies: all that is drawn of it, wrecked or not, but for wrecked PART_LOOSE parts */
};

typedef struct
{
    s16 ox, oy;  /* center offset from the boss center */
    u8 w, h;     /* sprite size */
    u8 hw, hh;   /* hitbox half sizes */
    u16 hp;
    u8 weight;   /* destruction percent */
    /* The art: its index in the stage's boss art (B<N>_ defines, boss_vt).
     * MGF's was an XRAM address. A PK_SPRITE's wrecked copy, in PAL1, is
     * the sheet after it (import_mgf.py writes them so). */
    u8 img;
    u8 opt;      /* PART_ */
    u8 kind;
    u8 parent;   /* destroyed along with this part, or NO_PARENT */
    u16 score;
} part_t;

/*
 * Scripted bosses. A boss_def_t with no fight() is run from tables instead
 * of code: a motion_t for how it moves, and a pattern_t per attack.
 */
enum
{
    PT_AIM,    /* a fan of count, step apart, aimed at the player */
    PT_DOWN,   /* a fan of count, step apart, straight down */
    PT_RING,   /* count evenly around, turning step each time */
    PT_SPIRAL, /* count arms, turning step each time: fire it often */
    PT_SPAWN,  /* launch an enemy: type arg, color step */
    PT_MIXED,  /* PT_RING, pink and blue by turns: an even count */
    PT_SPRAY,  /* boss_spray(): count 2, for bullet_cap; fire it every 8 frames */
};

enum
{
    WHEN_ALWAYS,
    WHEN_ANGRY, /* the core is below half its hit points */
    WHEN_DEAD,  /* part arg (or, for PT_SPAWN, the core angry) is destroyed */
    WHEN_LATE,  /* angry, or a minute in */
    WHEN_OPEN,  /* the core is open (part_shut) */
    WHEN_WILD,  /* open and angry */
};

typedef struct
{
    u8 part;   /* the part that fires; nothing once it is destroyed */
    u8 kind;   /* PT_ */
    u8 bullet; /* BK_ */
    u8 speed;
    u8 period; /* frames between volleys */
    u8 phase;  /* frame within the period it fires on */
    u8 count;
    u8 step;   /* angle step (256 to a turn) */
    u8 when;   /* WHEN_ */
    u8 arg;
} pattern_t;

typedef struct
{
    u8 enter_speed;     /* Q4 pixels a frame, coming down from the top */
    u8 y;               /* where it fights, game pixels */
    u8 amp_x, amp_y;    /* hover: sine sway in pixels... */
    u8 rate_x, rate_y;  /* ...at boss_t >> rate (0 = fastest) */
    /* Parts orbit_first to orbit_first + orbit_n - 1 circle the center on
     * an rx by ry ellipse, faster as they fall. orbit_n 0 for none. */
    u8 orbit_first, orbit_n, orbit_rx, orbit_ry;
    /* Parts chain_first to chain_first + chain_n - 1 trail the center one
     * after another, chain_gap frames apart, like a snake's body: the last
     * of them nearest the center. chain_n 0 for none; chain_n * chain_gap
     * up to 127 frames. The links are 32x32, and the part after them is
     * what they follow. */
    u8 chain_first, chain_n, chain_gap;
} motion_t;

/*
 * A scripted boss drawn in plane A's tile layer (bg.h), centered on the boss
 * and moving with it. Destroyed parts leave craters in it. Its map, tiles
 * and size are in the stage's art. (Stage 3 draws its hull from its hooks.)
 */
typedef struct
{
    u8 w, h;               /* in tiles, as the art's */
    const u8 (*socket)[2]; /* each part's top left tile: column, row,
                            * or NO_SOCKET for one not on the hull */
    u8 crater;             /* tile written over a one-tile part */
    u8 crater_big;         /* the first of four, over a larger part */
} hull_t;

struct boss_def
{
    const char *core_label; /* names the HUD bar */
    const part_t *parts;
    u8 n, core;
    u16 time_limit; /* frames before it escapes */
    void (*start)(void);
    /* Entry; returns TRUE once the boss is in position to fight. */
    bool (*enter)(void);
    /* Movement and attacks while fighting. */
    void (*fight)(void);
    /* Optional: after part positions are set each frame, move some of
     * them (orbiting pods), or the boss's tile layer. */
    void (*place)(void);
    /* Optional: a part's frame of its art this frame (MGF set the sprite's
     * image instead). */
    u8 (*frame)(u8 part);
    /* Optional: a part was destroyed. */
    void (*destroyed)(u8 part);
    /* Optional: each frame of the death throes. */
    void (*dying)(void);
    /* Optional: the boss is gone (destroyed, escaped, or the game reset). */
    void (*finish)(void);
    /* A scripted boss (no enter or fight): its motion and attacks. */
    const motion_t *motion;
    const pattern_t *patterns;
    u8 n_patterns;
    /* A volley that would put more bullets than this in the air is skipped
     * (0: no limit but the bullet slots). MGF capped only LEVIATHAN's. */
    u8 bullet_cap;
    /* SOLID_: flying into it destroys the ship. (MGF's could all be flown
     * over.) */
    u8 solid;
    /* The core is shut (it stops shots and takes no harm) while any of the
     * parts guard_first to guard_first + guard_n - 1 stands, as on the
     * Atari 7800. guard_n 0 for a core that is always open. guard_open
     * of them down is enough, if it isn't 0. */
    u8 guard_first, guard_n, guard_open;
    /* Its second wave of reinforcements is a gunship (boss.c's escorts). */
    bool gunship;
    /* Optional: the boss's body is a tile map (stages 5-9). */
    const hull_t *hull;
};

/* Shared with the boss scripts. */
extern u16 boss_t;       /* frames since the boss appeared */
extern u16 boss_fight_t; /* frames since the fight began: time the sway
                          * with this, so it starts where the entry ends */
extern s16 boss_x, boss_y; /* Q4 center, game space */
extern s16 part_px[BOSS_PARTS_MAX], part_py[BOSS_PARTS_MAX]; /* game pixels */
extern u16 part_hp[BOSS_PARTS_MAX];
extern bool part_dead[BOSS_PARTS_MAX];
extern u8 part_aim[BOSS_PARTS_MAX]; /* turret frame, 0 = down, clockwise */
extern u8 boss_destruction;         /* percent of the boss destroyed */
extern bool boss_escaped;
extern volatile u8 boss_touch; /* the ship is in a solid boss, hurt by it or not; for test scripts */
/* It stops shots and takes no harm, and nothing homes on it. boss.c keeps the
 * core's, for a boss with guards (guard_n); others may set them. */
extern bool part_shut[BOSS_PARTS_MAX];
extern volatile u16 boss_limit; /* def's time_limit, for test scripts to shorten */

void boss_reset(void);
void boss_start(const boss_def_t *def);
void boss_update(void);
void boss_damage(u8 part, u8 dmg);
/* A destroyed part grows back, whole. */
void boss_regrow(u8 part);
/* The scripted fight: motion, turrets and patterns, for a fight() that adds
 * to it. */
void boss_script_fight(void);
/* For a fight() that only moves the boss its own way: its patterns. */
void boss_script_attack(void);
bool boss_done(void);
bool boss_fighting(void);
void boss_hud(bool force);
/* AtariGammaForce's spray for the big ships' cores: a pink shot and a blue one
 * at the player, their arms swinging across each other through 30 degrees.
 * (MGF's cores spun spirals, half of them wasted away from the ship.) */
void boss_spray(s16 x, s16 y, u8 speed);
/* Flash a part, as a hit does: a warning. */
void boss_flash(u8 part);
/* Turn a turret part toward the player; returns the angle to the player. */
u8 boss_aim(u8 part);

#endif
