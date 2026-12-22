#ifndef STORY_H
#define STORY_H
#include <genesis.h>
#include "picture.h"

/* What gtools/import_story.py writes from story/ (gen/story.c), for cutscene.c. */

typedef struct
{
    const u32 *tiles;
    const u16 *map; /* row by row, 40 x 12 cells */
    const u16 *pal;
    u16 tiles_n;
} story_picture_t;

/* A palette entry's animation: the colours it takes in turn. */
typedef struct
{
    const u16 *seq;
    u8 n, entry;
    bool once; /* holds its last; or else loops */
} story_anim_t;

typedef struct
{
    u8 who; /* a portrait, or STORY_PICTURE */
    const char *text; /* its lines, the first the callsign's */
} story_page_t;
#define STORY_PICTURE 2

typedef struct
{
    story_picture_t pic; /* the 7800's; or */
    const picture_t *hires; /* drawn again for the Genesis, 40 x 16 cells */
    const char *head[2]; /* a briefing's, beside the portrait; or NULL */
    const story_page_t *pages;
    u8 pages_n;
    const story_anim_t *anim;
    u8 anim_n, rate; /* frames a step */
} story_scene_t;

#endif
