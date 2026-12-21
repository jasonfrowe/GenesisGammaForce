#ifndef JUKEBOX_H
#define JUKEBOX_H
#include <genesis.h>

/* AtariGammaForce's jukebox: every tune in the game, with meters and
 * dancers. On the title, past the boss rush. */
void jukebox_start(void);
/* A frame of it. Returns FALSE to go back to the title. */
bool jukebox_update(void);

#endif
