#ifndef ENEMIES_H
#define ENEMIES_H
#include <genesis.h>
#include "art.h" /* ET_ types */
#include "bg.h"

/* MGF's ground units sat on plane 0's sprites, of which a stage showed
 * stage_def_t.gspr_n; slots below that can hold ground units. */
#define EN_N 24 /* MGF's SPR_ENEMY_N */
#define GSPR_MAX 16
#define EN_GROUND(type) ((type) == ET_TURRET || (type) == ET_TANK || (type) == ET_GUNBOAT || (type) == ET_TRAIN)

/* Tiles the stage's enemy art takes, and load it from vt on. */
u16 enemies_art_tiles(const stage_gfx_t *g);
void enemies_load(const stage_gfx_t *g, u16 vt);

void enemies_reset(void);
/* Position in game pixels. Returns the slot, or -1 if full. */
s8 enemy_spawn(u8 type, u8 color, s16 gx, s16 gy, u8 param);
void enemies_update(u8 scroll);
/* Draw them where they are, without moving them (the results screen). */
void enemies_draw(void);
void enemy_damage(u8 slot, u8 dmg);
u8 enemies_alive(void);
/* Destroy every enemy on screen, as the hyper sword does to small fry. */
void enemies_kill_all(void);

/* Is the ship in a flying enemy? Ground units are flown over. */
bool enemies_touch(void);

extern volatile u8 enemy_touch;  /* the type (ET_) the ship is in, hurt by it or not; for test scripts */
extern volatile u8 enemy_no_art; /* spawns whose art the stage didn't load */

#endif
