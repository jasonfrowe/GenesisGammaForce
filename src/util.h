#ifndef UTIL_H
#define UTIL_H
#include <genesis.h>
#include "gen/tables.h"

/* MGF's util.h. */
#define COS8(a) (cos8[(u8)(a)])
#define SIN8(a) (cos8[(u8)((a) - 64)])

/* Angles: 256 to a circle, 0 right, 64 down, 128 left, 192 up. */
#define ANG_DOWN 64
#define ANG_UP 192

u8 rng8(void);
void rng_seed(u8 s);

/* Angle from the origin to (dx, dy). */
u8 angle_to(s16 dx, s16 dy);

/* Velocity component in 8.8 pixels per frame for a speed in 1/16 pixels per frame. */
static inline s16 vel88(s8 trig, u8 speed16)
{
    return (s16)(((s16)trig * (s16)speed16) >> 3);
}

static inline u8 absdiff8(u8 a, u8 b)
{
    return a > b ? (u8)(a - b) : (u8)(b - a);
}

/* VDP_loadTileData(..., DMA) for loads outside the DMA queue (whose flush
 * does this itself): the sound driver keeps off the cartridge meanwhile.
 * See Z80_setForceDelayDMA in main.c. */
static inline void tiles_dma(const u32 *tiles, u16 vt, u16 n)
{
    Z80_enableBusProtection();
    VDP_loadTileData(tiles, vt, n, DMA);
    Z80_disableBusProtection();
}

#endif
