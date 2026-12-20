#ifndef ART_H
#define ART_H
#include <genesis.h>

/*
 * Sprite art as gtools/import_mgf.py writes it (src/gen). A hardware sprite
 * is at most 32x32, so a bigger frame is several pieces, each a sprite of
 * its own; a frame's tiles are its pieces' tiles one after another.
 */
typedef struct
{
    u8 dx, dy; /* from the frame's top left: up to 255 (the warning is 192 wide) */
    u8 size;   /* SPRITE_SIZE(w, h) in cells */
    u8 tile;   /* first tile, from the frame's first */
} piece_t;

typedef struct
{
    u8 w, h;  /* the frame, in pixels */
    u8 n;     /* pieces */
    u8 tiles; /* a frame's tiles */
    const piece_t *p;
} layout_t;

/* Art in ROM: frames one after another, each lay->tiles long. */
typedef struct
{
    const u32 *tiles;
    const layout_t *lay;
    u8 frames;
} sheet_t;

/* A sheet kept in VRAM from power on, and where. */
typedef struct
{
    const sheet_t *sh;
    u16 vt;
} resident_t;

/* An enemy type's frames in one chain colour (enemies.h ET_, game.h COL_). */
typedef struct
{
    u8 type, color;
    const sheet_t *sh;
} enemy_art_t;

/* MGF's enemy types and chain colours, which the generated tables use. */
enum
{
    ET_NONE,
    ET_DART,    /* dives at the player */
    ET_SAUCER,  /* weaves down, fires fans */
    ET_DRONE,   /* stops, fires rings, leaves */
    ET_GUNSHIP, /* big, strafes, needles */
    ET_TURRET,  /* ground emplacement, scrolls with the map */
    ET_TANK,    /* ground, drives along a road; param: speed, bit 7 = left */
    ET_WASP,    /* weaves down, stings with aimed needles */
    ET_GUNBOAT, /* on the sea, sails up the screen, heavy guns */
    ET_TRAIN,   /* armoured car on stage 4's railway; param 0 = locomotive */
    ET_COUNT,
};

/* Chain colors. Gray enemies never touch the chain. */
enum
{
    COL_RED,
    COL_BLUE,
    COL_YELLOW,
    COL_GRAY,
};

/* A group of enemies: count of them, gap frames apart, each dx further
 * across. MGF's stage script (stage.h there), from its waves.py and stages.py. */
typedef struct
{
    u16 at; /* scroll distance in pixels */
    u8 type;
    u8 color;
    u8 x;
    s8 dx;
    u8 count;
    u8 gap;
    u8 param;
} wave_t;

/* A ground unit placed on the map: y is its center measured up from the
 * bottom of the map, and it spawns as that row scrolls onto the screen. */
typedef struct
{
    u16 y;
    u8 x;
    u8 type;
    u8 color;
    u8 param;
} ground_t;

#endif
