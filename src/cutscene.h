#ifndef CUTSCENE_H
#define CUTSCENE_H
#include <genesis.h>

/* AtariGammaForce's cutscenes: one before each stage, and the epilogue. */
#define SCENE_EPILOGUE 9 /* scene n, 0-based, comes before stage n */

extern volatile u8 no_cutscenes; /* poked by test scripts */

/* Take the screen over and show scene n. The stage's art and palettes are
 * overwritten: stage_load() must follow the scene. */
void cutscene_start(u8 n);
/* A frame of it. Returns FALSE once it is over. */
bool cutscene_update(void);

#endif
