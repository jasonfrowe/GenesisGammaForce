#ifndef FX_H
#define FX_H
#include <genesis.h>

void fx_reset(void);
/* Explosion centered at game pixel (gx, gy). big: 32x32, else 16x16. */
void fx_explode(s16 gx, s16 gy, u8 big);
/* Small flash at a bullet-space point (hits, absorbed bullets). */
void fx_spark(u8 bx, u8 by);
/* Explosions drift down with the scroll when scroll is nonzero. */
void fx_update(u8 scroll);

#endif
