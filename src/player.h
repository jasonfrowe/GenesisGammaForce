#ifndef MGF_PLAYER_H
#define MGF_PLAYER_H

#include <genesis.h>

/* Guns are indexed by the A/B/C buttons held (A=1, B=2, C=4). The swords
 * have buttons of their own. */
enum
{
    WP_NONE = 0,
    WP_VULCAN = 1,  /* A */
    WP_HOMING = 2,  /* B */
    WP_PLASMA = 3,  /* A+B homing plasma */
    WP_SPREAD = 4,  /* C */
    WP_WIDE = 5,    /* A+C wide shot */
    WP_MISSILE = 6, /* B+C homing missiles */
    WP_ALL = 7,     /* A+B+C: fires the Vulcan */
    WP_SWORD = 8,
    WP_HYPER = 9,
};

#define SWORD_GAUGE_MAX 48

/*
 * Weapon levels, after Radiant Silvergun: each gun and the sword gains
 * experience from what it destroys, and every level fires faster. The
 * Vulcan, the strongest, learns at half the rate, so the weaker weapons are
 * worth using to level them. MGF had five levels, up to 3.5 times LV1's
 * damage; but its stages throw the same 7 to 13 HP a second from first to
 * last, and the top ones cleared them unaimed (gtools/balance.py).
 */
#define WP_LEVELS 3 /* shown LV1 to LV3 */
extern u8 wp_level[10]; /* 0 to WP_LEVELS - 1, by weapon */
/* The weapon dealing the damage being applied right now: set before
 * tgt_damage(), so a kill can be credited to it. */
extern u8 hit_weapon;
/* Credit hit_weapon with experience for a kill. */
void weapon_xp(u8 xp);

enum
{
    PL_ALIVE,
    PL_DEAD,
};

extern s16 pl_x, pl_y;   /* Q4 game space, ship center */
extern u8 pl_bx, pl_by; /* ship center in bullet space, for hit tests */
extern u8 pl_state;
extern u8 pl_lives;
extern u8 pl_weapon;
extern u8 sword_gauge;
extern bool sword_active;
extern u8 sword_x0, sword_x1, sword_y0, sword_y1; /* bullet space */
extern u8 hyper_timer;

void player_reset(void);
void player_respawn(void);
/* The ship as it is without armour, for screens that aren't the game's. */
void player_unpaint(void);
void player_update(bool controls);
void player_hit(void);
bool player_vulnerable(void);
void sword_absorb(void);
void player_hud(bool force);
void player_hide(void);

#endif
