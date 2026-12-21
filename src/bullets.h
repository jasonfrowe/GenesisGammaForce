#ifndef BULLETS_H
#define BULLETS_H
#include <genesis.h>

/* Enemy bullets. Pink ones can be absorbed by the radiant sword. */
enum
{
    BK_NONE,
    BK_PINK,
    BK_BLUE,
    BK_PINK_BIG,
    BK_BLUE_BIG,
    BK_NEEDLE, /* pink, drawn pointing down */
};

#define BK_IS_PINK(k) ((k) == BK_PINK || (k) == BK_PINK_BIG || (k) == BK_NEEDLE)

extern u8 bullet_count;

void bullets_reset(void);
/* Fire from game pixel (gx, gy) at angle with speed in 1/16 px per frame. */
void bullet_fire(s16 gx, s16 gy, u8 angle, u8 speed, u8 kind);
/* n bullets from one place, the first at angle and each step further round,
 * the kinds taking turns. For rings and fans: launching them together is
 * much cheaper than a bullet_fire() each (MGF looped over that). */
void bullet_volley(s16 gx, s16 gy, u8 angle, u8 speed, u8 kind, u8 kind2, u8 n, u8 step);
/* n bullets centred on angle, step apart. */
void bullet_fan(s16 gx, s16 gy, u8 angle, u8 speed, u8 kind, u8 n, u8 step);
void bullets_update(void);
/* Remove every bullet, converting each to points. Returns how many. */
u8 bullets_cancel_all(void);

#endif
