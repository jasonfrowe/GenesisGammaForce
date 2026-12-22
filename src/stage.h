#ifndef STAGE_H
#define STAGE_H
#include <genesis.h>
#include "art.h"
#include "bg.h"

enum
{
    SP_INTRO,
    SP_WAVES,
    SP_WARNING,
    SP_BOSS,
    SP_CLEAR,
};

typedef struct boss_def boss_def_t;

/* MGF's stage_def_t. Its ROM file names and bank offsets became gfx, the
 * art and script import_mgf.py wrote (bg.h); its music file names, tracks. */
typedef struct
{
    const stage_gfx_t *gfx;
    const char *name, *title, *warning;
    const u8 *music, *boss_music;
    u8 speed;  /* ground scroll, pixels per frame in 1/256 */
    u8 gspr_n; /* ground units this stage shows at once, up to GSPR_MAX */
    /* Rockets from behind the ship (rockets.c). */
    bool rockets;
    /* The ground colours that fade (stage_gfx_t's fade_first) dim toward
     * black as the scroll goes from fade_from to fade_to pixels. */
    u16 fade_from, fade_to;
    bool blizzard; /* weather.c */
    const boss_def_t *boss; /* NULL: not ported yet, the stage just ends */
} stage_def_t;

extern u8 stage_phase;
extern u8 stage_num;                /* 0-based */
extern volatile u8 stages_done;     /* finished since the game began, wherever it began:
                                     * enemies.c's toughness; volatile for test scripts */
extern const stage_def_t *stage;    /* stage_defs[stage_num] */
extern volatile u8 first_stage;     /* where a new game starts, for testing;
                                     * STAGE_COUNT for the boss rush */
/* The boss rush, chosen on the title screen: every stage, but straight
 * to its boss. */
extern bool stage_boss_rush;
extern volatile u8 test_boss; /* poked by test scripts: skip each stage to its boss */

/* Make stage n current and load its art, the display off meanwhile. */
void stage_load(u8 n);
/* Load stage n's boss art over the sky, and its palette into PAL3. */
void boss_art_load(u8 n);
/* Load boss sheet img's wreck over it, if it wasn't loaded with the rest
 * (boss_wreck_late). FALSE if this frame's vblank is too full: try again. */
bool boss_wreck_load(u8 img);
/* A big gun (bigger than a 16x16 turret) has room for one frame of its
 * own, boss_part_vt[part], not all eight: 0 for every other part. This loads
 * its frame f if another is there; if the vblank is too full it waits. */
void boss_frame_load(u8 part, u8 img, u8 f);
extern u16 boss_part_vt[];
bool stage_is_last(void);
const char *stage_title(u8 n);
void stage_reset(void);
/* Send a group of enemies in now: a boss's reinforcements (boss.c). */
void stage_escort(const wave_t *w);
/* Runs the script for this frame; scroll is the pixels scrolled. */
void stage_update(u8 scroll);
void stage_chain_popup(u16 bonus);
/* Big centered message in the playfield for a time; NULL clears it. */
void stage_message(const char *line1, const char *line2, u8 frames);

/* Where boss_art_load() put each of the boss's sheets (boss_def parts' img). */
extern u16 boss_vt[24];
extern volatile u16 boss_vt_end; /* the first tile after them, for play scripts: VT_STAGE_END at most */
extern const sheet_t *const *boss_sheets; /* and the sheets themselves */
extern u16 boss_portrait_vt;
extern u8 boss_wreck_pal; /* the palette of its wrecks */

#endif
