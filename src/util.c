#include "util.h"

static u8 rng_a = 0x5A, rng_b = 0xC3;

u8 rng8(void)
{
    /* xorshift-ish 16-bit state, cheap on the 6502. */
    u8 t = (u8)(rng_a ^ (rng_a << 3));
    rng_a = rng_b;
    rng_b = (u8)(rng_b ^ (rng_b >> 5) ^ t ^ (t >> 2));
    return rng_b;
}

void rng_seed(u8 s)
{
    rng_a = (u8)(s | 1);
    rng_b = (u8)(s ^ 0xC3);
}

u8 angle_to(s16 dx, s16 dy)
{
    u16 ux = (u16)(dx < 0 ? -dx : dx);
    u16 uy = (u16)(dy < 0 ? -dy : dy);
    while (ux >= 16 || uy >= 16) {
        ux >>= 1;
        uy >>= 1;
    }
    u8 a = atan16[(u8)(uy * 16 + ux)];
    if (dx < 0)
        a = (u8)(128 - a);
    if (dy < 0)
        a = (u8)(-a);
    return a;
}
