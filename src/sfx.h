#ifndef SFX_H
#define SFX_H
#include <genesis.h>

/* MGF's sound effects (its gen/sfx_ids.h), played as PCM samples that
 * gtools/generate_sfx.py renders from its OPL2 streams (sfx.c). */
enum
{
    SFX_VULCAN,
    SFX_HOMING,
    SFX_SPREAD,
    SFX_PLASMA,
    SFX_SWORD,
    SFX_HYPER,
    SFX_PLAYER_DIE,
    SFX_CHAIN,
    SFX_ABSORB,
    SFX_CLEAR,
    SFX_LOCK,
    SFX_EXTEND,
    SFX_LEVELUP,
    SFX_ENEMY_FIRE,
    SFX_EXPLODE,
    SFX_BIG_EXPLODE,
    SFX_WARNING,
    SFX_BOSS_HIT,
    SFX_HISS, /* not MGF's: stage 7's rockets (rockets.c) */
    SFX_BLIP, /* not MGF's: the cutscenes' teletype */
    SFX_COUNT,
};

/* Priorities within a channel: a lower one never cuts off a higher one. */
#define SFX_PRI_FIRE 1
#define SFX_PRI_DESTROY 2
#define SFX_PRI_EVENT 3
#define SFX_PRI_TOP 4

void sfx_init(void);
void sfx_player(u8 id, u8 priority);
void sfx_enemy(u8 id, u8 priority);

#endif
