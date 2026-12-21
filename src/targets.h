#ifndef TARGETS_H
#define TARGETS_H
#include <genesis.h>

/*
 * Everything the player can shoot, rebuilt every frame as boxes in
 * bullet space so a hit test is four byte compares. ref says what the
 * box belongs to: an enemy slot, or TGT_BOSS + a boss part.
 */
#define TGT_N 48
#define TGT_BOSS 0x40
#define TGT_NONE 0xFF /* stops shots; nothing can hurt it */

extern u8 tgt_n;
/* MGF kept an array per field; one of structs is far cheaper to walk (and
 * to fill: a boss adds 11 or more a frame) on the 68000. */
typedef struct
{
    u8 x0, x1, y0, y1;
    u8 mx, my; /* the middle */
    u8 ref;
    u8 shut; /* stops shots, but nothing homes on it or locks on */
} tgt_t;
extern tgt_t tgt[TGT_N];

void tgt_clear(void);
/* Box centered at (gx, gy) game pixels with half sizes hw, hh. Skipped if off screen. */
void tgt_add(s16 gx, s16 gy, u8 hw, u8 hh, u8 ref);
/* Index of the first box containing the bullet-space point, or -1. */
s8 tgt_hit(u8 bx, u8 by);
/* The same for either of two points one above the other (by, by2): MGF's
 * vulcan bolt tested its top, then its bottom. One pass over the boxes. */
s8 tgt_hit2(u8 bx, u8 by, u8 by2);
/* Index of the box nearest the point, or -1 if there are none. */
s8 tgt_nearest(u8 bx, u8 by);
/* Apply damage to whatever box i belongs to. */
void tgt_damage(u8 i, u8 dmg);

#endif
