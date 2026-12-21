#ifndef HISCORE_H
#define HISCORE_H
#include <genesis.h>

/* AtariGammaForce's high score tables: five a difficulty, with initials,
 * kept in the cartridge's battery RAM; and one for the boss rush (MGF's
 * RUSH HI). */
#define HS_RUSH 3 /* the tables before it: game.h's DIFF_ */
#define HS_TABLES 4

void hiscore_load(void);
/* The best score of table t, SCORE_DIGITS digits. */
const u8 *hiscore_top(u8 t);

/* After a game: score_d goes into table t, if it belongs there, with three
 * initials, and the table shows for a while. */
void hiscore_enter(u8 t);
/* The title, left alone: every table in turn. */
void hiscore_attract(void);
/* A frame of either. Returns FALSE once it is over. */
bool hiscore_update(void);

#endif
