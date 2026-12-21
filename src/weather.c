#include "weather.h"
#include "bg.h"
#include "game.h"
#include "sprites.h"
#include "stage.h"
#include "util.h"
#include "vram.h"

/* The ship flies at 32 (24 firing, 18 with the sword out). The 7800's wind is
 * a third stronger, but its icebergs only push the ship; these destroy it. */
#define WIND 6
#define WIND_GUST 12

/* A gust in the last GUST frames of every CYCLE. */
#define CYCLE 192
#define GUST 60
#define PALE_GUST 3 /* bg_pale()'s most */

#define FLAKES 12 /* SG_SNOW's room */
#define GONE 0x7FFF

bool weather_storm;
u8 weather_wind;
static struct
{
    s16 x, y; /* screen */
} flake[FLAKES];
static u8 clock, pale;

void weather_reset(void)
{
    weather_storm = FALSE;
    weather_wind = 0;
    clock = pale = 0;
    for (u8 k = 0; k < FLAKES; k++)
        flake[k].y = GONE;
    bg_pale(0);
}

/* The 7800's two stretches, in pixels scrolled. */
static bool blowing(void)
{
    if (!stage->blizzard)
        return FALSE;
    if (stage_phase == SP_BOSS)
        return weather_storm;
    u16 d = bg_distance;
    return stage_phase == SP_WAVES && ((d >= 1280 && d < 1792) || (d >= 2304 && d < 2816));
}

void weather_update(void)
{
    if (!stage->blizzard)
        return;
    bool storm = blowing(), gust = FALSE;
    if (storm) {
        if (++clock >= CYCLE)
            clock = 0;
        gust = clock >= CYCLE - GUST;
    } else {
        clock = 0;
    }

    /* The wind and the light change over a few frames, not at once. */
    u8 want = storm ? (gust ? WIND_GUST : WIND) : 0;
    if (frame_count & 1) {
        if (weather_wind < want)
            weather_wind++;
        else if (weather_wind > want)
            weather_wind--;
    }
    if ((frame_count & 3) == 0) {
        want = gust ? PALE_GUST : 0;
        if (pale != want) {
            pale += pale < want ? 1 : -1;
            bg_pale(pale);
        }
    }

    /* The snow. A streak that leaves comes back in from the right or the
     * top; they start one at a time, and when it is over fly on out. */
    bool fresh = storm && (frame_count & 3) == 0;
    s16 vx = gust ? 9 : 6;
    for (u8 k = 0; k < FLAKES; k++) {
        s16 x = flake[k].x, y = flake[k].y;
        if (y == GONE) {
            if (!fresh)
                continue;
            fresh = FALSE;
        } else {
            x -= vx;
            y += 3 + (k & 1);
        }
        if (y >= SCREEN_H || x <= PF_X - 16) {
            if (!storm) {
                flake[k].y = GONE;
                continue;
            }
            u8 r = rng8();
            if (r & 1) {
                x = PF_X + PF_W - 1;
                y = r;
            } else {
                x = (s16)(PF_X + 32 + (r >> 1) + (r >> 2));
                y = -7;
            }
        }
        flake[k].x = x;
        flake[k].y = y;
        spr_add(SG_SNOW, x, y, SPRITE_SIZE(2, 1),
                TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE, VT_SNOW + ((k & 1) ? 0 : SNOW_FT)));
    }
}
