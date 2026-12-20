#ifndef SHOTS_H
#define SHOTS_H
#include <genesis.h>

/* Player projectiles. */
enum
{
    SK_NONE,
    SK_VULCAN,
    SK_SPREAD,
    SK_HOMING,
    SK_BACK,
    SK_SPARK,   /* homing plasma link, drawn for one frame */
    SK_MISSILE, /* homing missile, chases one locked target */
};

void shots_reset(void);
/* From bullet-space pixel (bx, by), angle and speed in 1/16 px per frame. */
void shot_fire(u8 kind, u8 bx, u8 by, u8 angle, u8 speed);
/* A plasma link segment at a bullet-space point. */
void shot_spark(u8 bx, u8 by);
/* A missile that chases the target whose tgt_ref is ref. */
void shot_missile(u8 bx, u8 by, u8 angle, u8 ref);
u8 shots_count(u8 kind);
void shots_update(void);

#endif
