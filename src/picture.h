#ifndef PICTURE_H
#define PICTURE_H
#include <genesis.h>

/*
 * A full-colour picture (gtools/import_pictures.py): its own tiles, a map
 * whose words hold the palette and flips and a tile index counted from the
 * picture's first tile, and the palettes it brings (from PAL pal_first on;
 * a picture can also draw with ones it doesn't bring, as the title does
 * with PAL0).
 */
typedef struct
{
    u8 w, h; /* in cells */
    u16 tiles_n;
    u8 pal_first, pal_n;
    const u32 *tiles;
    const u16 *map;
    const u16 *pals;
} picture_t;

/* Show p at (col, row) of plane, with the display off. Its tiles go from vt,
 * the first split of them; the rest from vt2 (VRAM has room for a whole
 * screen only in two pieces). */
void pic_show(const picture_t *p, VDPPlane plane, u8 col, u8 row, u16 vt, u16 split, u16 vt2);
/* The two halves of it: the tiles, then the map and the palettes. */
void pic_load(const picture_t *p, u16 vt, u16 split, u16 vt2);
void pic_map(const picture_t *p, VDPPlane plane, u8 col, u8 row, u16 vt, u16 split, u16 vt2);

#endif
