#ifndef MUSIC_H
#define MUSIC_H
#include <genesis.h>
#include "resources.h"

/* XGM2 tracks (res/music.res, from gtools/generate_music.py). MGF streamed
 * VGM files from its ROM by name; these are the tracks themselves. */
void music_init(void);
void music_play(const u8 *track);      /* loops */
void music_play_once(const u8 *track); /* a jingle: once, then silence */
void music_stop(void);
void music_pause(bool on);

#endif
