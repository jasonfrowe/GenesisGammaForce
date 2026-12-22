// Full-colour pictures (picture.h).
#include "picture.h"

void pic_load(const picture_t *p, u16 vt, u16 split, u16 vt2)
{
    u16 n = p->tiles_n < split ? p->tiles_n : split;
    VDP_loadTileData(p->tiles, vt, n, DMA);
    if (p->tiles_n > n)
        VDP_loadTileData(p->tiles + n * 8, vt2, (u16)(p->tiles_n - n), DMA);
}

void pic_show(const picture_t *p, VDPPlane plane, u8 col, u8 row, u16 vt, u16 split, u16 vt2)
{
    pic_load(p, vt, split, vt2);
    pic_map(p, plane, col, row, vt, split, vt2);
}

void pic_map(const picture_t *p, VDPPlane plane, u8 col, u8 row, u16 vt, u16 split, u16 vt2)
{
    u16 cells[64];
    const u16 *m = p->map;
    for (u8 y = 0; y < p->h; y++) {
        for (u8 x = 0; x < p->w; x++) {
            u16 w = *m++;
            u16 i = w & TILE_INDEX_MASK;
            cells[x] = (u16)((w & ~TILE_INDEX_MASK) + (i < split ? vt + i : vt2 + (i - split)));
        }
        VDP_setTileMapDataRow(plane, cells, (u16)(row + y), col, p->w, CPU);
    }
    PAL_setColors((u16)(p->pal_first * 16), p->pals, (u16)(p->pal_n * 16), CPU);
}
