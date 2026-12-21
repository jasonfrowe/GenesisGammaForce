#ifndef SPRITES_H
#define SPRITES_H
#include <genesis.h>
#include "art.h"

/*
 * The sprite list, built afresh each frame. MGF kept sprites in fixed slots
 * of three lists and edited them in place; here each module adds what it
 * shows this frame, in groups, and spr_end() puts the list together.
 *
 * The VDP shows 80 sprites, and on any one line 20 (or 320 pixels of
 * them); past that it drops whatever comes later in the list. The list is
 * in depth order, front first: the first entry is drawn on top. When there
 * are more than 80, groups give way in spr_drop order (snow and
 * effects first, the player and text last), and within a group the starting point turns every
 * frame, so a different few go missing each frame (flicker) instead of the
 * same ones.
 *
 * The player's and the boss's groups keep their order instead: their
 * sprites lie over each other.
 *
 * While there is a sky (spr_over_sky, set by bg.c) its plane is high
 * priority: ground units, low, go under its clouds and towers, and spr_end()
 * makes everything else high. The side panels are high too, but on a plane,
 * and a high sprite shows over a high plane. So 14 masks come first in the
 * list, low and opaque, 32 pixels wide behind each panel's inner edge: the
 * front sprite takes the pixel, and the panel covers the mask. They leave 66
 * sprites, 18 a line. Nothing may be drawn further out than they reach.
 *
 * spr_add() stores one hardware sprite (at most 32x32). spr_put() adds a
 * frame of art in its pieces, mirrored if asked, leaving out pieces off the
 * screen.
 */
enum
{
    SG_TEXT,   /* playfield text, banners */
    SG_BULLET, /* enemy bullets: MGF drew them over everything else */
    SG_FX,     /* explosions, sparks */
    SG_SNOW,   /* the weather: the first to give way */
    SG_PLAYER, /* lock-on, beam, sword, the ship and its flames */
    SG_SHOT,
    SG_ENEMY,  /* airborne */
    SG_BOSS,
    SG_GROUND, /* ground units, under everything that flies */
    SG_COUNT,
};

#define SPR_MAX 80

extern VDPSprite spr_stage[];
extern u8 spr_n[SG_COUNT];
extern const u8 spr_cap[SG_COUNT];
extern const u16 spr_base[SG_COUNT];
extern volatile u16 spr_dropped; /* sprites that found no room: total since power on */

void spr_begin(void);

/* x, y: the top left on screen, in pixels. size: SPRITE_SIZE(w, h) in cells.
 * Keep x above -128: a sprite at the VDP's x 0 masks the line. */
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

/* For a loop that adds many sprites to a group (bullets, shots): where
 * the next goes, where the group's room ends, and the count to keep once
 * done. Cheaper than spr_add() each, which the 68000 feels at 64 bullets. */
static inline VDPSprite *spr_open(u8 group)
{
    return &spr_stage[spr_base[group] + spr_n[group]];
}

static inline VDPSprite *spr_room_end(u8 group)
{
    return &spr_stage[spr_base[group] + spr_cap[group]];
}

static inline void spr_close(u8 group, VDPSprite *e)
{
    spr_n[group] = (u8)(e - &spr_stage[spr_base[group]]);
}

/* A frame laid out as lay, its first tile in attr; x, y its top left.
 * hflip mirrors it (the pieces trade places too). */
void spr_put(u8 group, s16 x, s16 y, const layout_t *lay, u16 attr, bool hflip);

extern bool spr_over_sky;

/* Build the VDP's list and queue it for the vblank. */
void spr_end(void);

extern volatile u8 spr_count; /* sprites in the last list */
#ifdef PROFILE
/* Per-line load, counted only in PROFILE builds (it costs a few percent). */
extern volatile u16 spr_line_over; /* lines with more than 20 sprites: total since power on */
extern volatile u8 spr_line_peak;  /* most sprites on one line, since power on */
#endif

#endif
