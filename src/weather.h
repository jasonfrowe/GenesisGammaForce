#ifndef WEATHER_H
#define WEATHER_H
#include <genesis.h>

/*
 * Stage 5's blizzards, from AtariGammaForce (stage5.bas); MegaGammaForce
 * has no weather. Snow drives across the screen, the wind pushes the ship to
 * the left, and in its gusts the ice turns paler, so what stands on it is
 * harder to see. They blow over two stretches of the stage, and in the boss
 * fight while weather_storm is set.
 */
extern bool weather_storm; /* for a boss to raise one */
extern u8 weather_wind;    /* Q4 pixels a frame, to the left */

void weather_reset(void);
/* Before player_update(), which takes the wind from here. */
void weather_update(void);

#endif
