#ifndef SPRITES_H
#define SPRITES_H
#include <genesis.h>

/*
 * The sprite list, built afresh each frame. The VDP shows 80 sprites, and
 * on any one line 20 (or 320 pixels of them); past that it drops whatever
 * comes later in the list. So sprites are added in groups, and the list is
 * put together in group order, most important first; within a group the
 * starting point turns every frame, so when there are too many, a
 * different few go missing each frame (flicker) instead of the same ones.
 *
 * spr_add() is inline and only stores the entry in the VDP's own format:
 * callers leave out what is off the screen.
 */
enum
{
    SG_PLAYER, /* the ship, its flames, the sword */
    SG_BOSS,
    SG_ENEMY,
    SG_BULLET,
    SG_SHOT,
    SG_FX,
    SG_COUNT,
};

#define SPR_MAX 80

extern VDPSprite spr_stage[];
extern u8 spr_n[SG_COUNT];
extern const u8 spr_cap[SG_COUNT];
extern const u8 spr_base[SG_COUNT];
extern volatile u16 spr_dropped; /* sprites that found no room: total since power on */

void spr_begin(void);

/* x, y: the top left on screen, in pixels. size: SPRITE_SIZE(w, h) in cells. */
static inline void spr_add(u8 group, s16 x, s16 y, u8 size, u16 attr)
{
    u8 i = spr_n[group];
    if (i >= spr_cap[group]) {
        spr_dropped++;
        return;
    }
    VDPSprite *e = &spr_stage[spr_base[group] + i];
    e->y = (s16)(y + 128);
    e->size = size;
    e->attribut = attr;
    e->x = (s16)(x + 128);
    spr_n[group] = (u8)(i + 1);
}

/* Build the VDP's list and queue it for the vblank. */
void spr_end(void);

extern volatile u8 spr_count; /* sprites in the last list */
#ifdef PROFILE
/* Per-line load, counted only in PROFILE builds (it costs a few percent). */
extern volatile u16 spr_line_over; /* lines with more than 20 sprites: total since power on */
extern volatile u8 spr_line_peak;  /* most sprites on one line, since power on */
#endif

#endif
