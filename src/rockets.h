#ifndef ROCKETS_H
#define ROCKETS_H
#include <genesis.h>

/*
 * Stage 7's rockets, from AtariGammaForce (stage7.bas); MegaGammaForce has
 * none. The rail bases fire them up the screen from behind: one shows its
 * nose under the ship, blinking red and yellow and hissing, then shoots up.
 * Touching it is death, and shots stop on it.
 */
void rockets_reset(void);
/* After tgt_clear() and before player_update(). */
void rockets_update(void);

#endif
