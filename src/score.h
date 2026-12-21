#ifndef SCORE_H
#define SCORE_H

#include <genesis.h>

#define SCORE_DIGITS 7

extern u8 score_d[SCORE_DIGITS]; /* most significant first */
extern u8 hiscore_d[SCORE_DIGITS];
extern u8 score_extends; /* extra lives earned, not yet handed out */

/*
 * The chain, after Radiant Silvergun: destroy three enemies of one color
 * in a row to complete a set. Each completed set raises the chain and pays
 * a growing bonus. A different color part way through a set breaks the
 * chain. After a completed set, any color may start the next one.
 */
extern u8 chain_level;
extern u8 chain_max;
extern u8 chain_color;
extern u8 chain_count; /* kills in the current color run, 0-3 (3 = set complete) */
extern u16 chain_last_bonus;

void score_reset(void);
void score_add(u16 pts);
/* Register a kill. Returns the bonus paid, 0 if no set was completed. */
u16 chain_kill(u8 color);
/* Lose the chain (on death); chain_max is kept for the results. */
void chain_break(void);
void score_hud(bool force);
/* Just the high score, for the title screen. */
void score_hud_hiscore(void);
/* Put a table's high score in play (hiscore.h). */
void hiscore_select(u8 table);
/* Is score a above b? */
bool digits_above(const u8 *a, const u8 *b);

#endif
