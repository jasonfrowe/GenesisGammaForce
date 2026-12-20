#include "game.h"
#include "hud.h"
#include "score.h"
#include "vram.h"

u8 score_d[SCORE_DIGITS];
u8 hiscore_d[SCORE_DIGITS] = {0, 0, 5, 0, 0, 0, 0};
/* The boss rush keeps its own high score. hiscore_d is the one in play;
 * this is the other, and hi_rush says which is which. */
static u8 hi_other[SCORE_DIGITS] = {0, 0, 5, 0, 0, 0, 0};
static bool hi_rush;

u8 chain_level;
u8 chain_max;
u8 chain_color;
u8 chain_count;
u16 chain_last_bonus;
u8 score_extends;

/* The next extend, in tens of thousands: 50,000, 100,000, then every 100,000. */
#define EXTEND_FIRST 5
#define EXTEND_EVERY 10
static u16 next_extend;

static bool score_dirty, chain_dirty;

/* The chain's bonus: 100, 200, 500, then 250 more a step, up to 10,000. */
static u16 chain_bonus(u8 level)
{
    if (level <= 2)
        return level * 100;
    if (level >= 41)
        return 10000;
    return 500 + (u16)(level - 3) * 250;
}

void score_reset(void)
{
    memset(score_d, 0, sizeof(score_d));
    chain_level = 0;
    chain_max = 0;
    chain_count = 0;
    chain_color = COL_GRAY;
    chain_last_bonus = 0;
    score_extends = 0;
    next_extend = EXTEND_FIRST;
    score_dirty = chain_dirty = TRUE;
}

/* MGF's memcmp(a, b) > 0: SGDK has no memcmp. */
static bool digits_above(const u8 *a, const u8 *b)
{
    for (u8 i = 0; i < SCORE_DIGITS; i++)
        if (a[i] != b[i])
            return a[i] > b[i];
    return FALSE;
}

void score_add(u16 pts)
{
    static const u16 pow10[5] = {10000, 1000, 100, 10, 1};
    u8 add[5];
    for (u8 i = 0; i < 5; i++) {
        u8 d = 0;
        while (pts >= pow10[i]) {
            pts -= pow10[i];
            d++;
        }
        add[i] = d;
    }
    u8 carry = 0;
    for (s16 i = SCORE_DIGITS - 1; i >= 0; i--) {
        s16 ai = (s16)(i - (SCORE_DIGITS - 5));
        u8 v = (u8)(score_d[i] + carry + (ai >= 0 ? add[ai] : 0));
        carry = v >= 10;
        score_d[i] = carry ? (u8)(v - 10) : v;
    }
    if (carry)
        memset(score_d, 9, sizeof(score_d)); /* counter stop */
    u16 ten_k = (u16)(score_d[0] * 100 + score_d[1] * 10 + score_d[2]);
    while (next_extend <= ten_k) {
        next_extend = next_extend < EXTEND_EVERY ? EXTEND_EVERY : next_extend + EXTEND_EVERY;
        score_extends++;
    }
    if (digits_above(score_d, hiscore_d))
        memcpy(hiscore_d, score_d, SCORE_DIGITS);
    score_dirty = TRUE;
}

/*
 * Three of one color in a row completes a set and pays a bonus. Every
 * further kill of that color pays the next bonus up. A new color starts a
 * new set: the chain carries on if the run before it was complete (three
 * or more), and breaks if it was cut short.
 */
u16 chain_kill(u8 color)
{
    if (color == COL_GRAY)
        return 0;
    chain_dirty = TRUE;
    if (chain_count && color == chain_color) {
        if (chain_count < 3)
            chain_count++;
    } else {
        if (chain_count && chain_count < 3)
            chain_level = 0; /* broken mid-set */
        chain_color = color;
        chain_count = 1;
    }
    if (chain_count < 3)
        return 0;
    if (chain_level < 99)
        chain_level++;
    if (chain_level > chain_max)
        chain_max = chain_level;
    chain_last_bonus = chain_bonus(chain_level);
    score_add(chain_last_bonus);
    return chain_last_bonus;
}

void chain_break(void)
{
    chain_level = 0;
    chain_count = 0;
    chain_color = COL_GRAY;
    chain_last_bonus = 0;
    chain_dirty = TRUE;
}

#define DIGITS_GOLD 10 /* the gold digits follow the cyan ones */

/* Seven big digits across the left panel from text row row (MGF's HUD
 * sprites; panel tiles here). */
/* The digits shown, so that only the ones that change are drawn again
 * (MGF moved its digit sprites' images, which cost it nothing). */
static u8 shown_score[SCORE_DIGITS], shown_hi[SCORE_DIGITS];

static void big_digits(const u8 *d, u8 *shown, u8 row, u8 set, bool force)
{
    for (u8 i = 0; i < SCORE_DIGITS; i++) {
        if (!force && shown[i] == d[i])
            continue;
        shown[i] = d[i];
        hud_gfx(i, row, (u16)(VT_DIGITS + (d[i] + set) * DIGITS_FT), 1, 2, PAL_FIRE);
    }
}

void score_hud_hiscore(void)
{
    big_digits(hiscore_d, shown_hi, 6, DIGITS_GOLD, TRUE);
}

void score_hud(bool force)
{
    /* Score in cyan on rows 2-3, high score in gold on rows 6-7. */
    if (score_dirty || force) {
        score_dirty = FALSE;
        big_digits(score_d, shown_score, 2, 0, force);
        big_digits(hiscore_d, shown_hi, 6, DIGITS_GOLD, force);
    }
    if (chain_dirty || force) {
        chain_dirty = FALSE;
        hud_text(0, 10, "x", HC_GRAY, HC_PANEL);
        hud_u16(1, 10, chain_level, 2, chain_level ? HC_WHITE : HC_DIM, HC_PANEL);
        /* Three gems, lit in the run's color as it builds: frames unlit,
         * red, blue, yellow (MGF switched the lit one's palette). */
        for (u8 i = 0; i < 3; i++) {
            bool lit = i < chain_count && chain_color != COL_GRAY;
            hud_gfx((u8)(1 + i * 2), 11, (u16)(VT_GEM + (lit ? 1 + chain_color : 0) * GEM_FT), 1, 1, PAL_ENEMY);
        }
        hud_u16(1, 13, chain_last_bonus, 5, HC_ORANGE, HC_PANEL);
    }
}

/* Saving the high scores is milestone 5 (SRAM, with AGF's table). */
void hiscore_select(bool rush)
{
    if (rush == hi_rush)
        return;
    u8 t[SCORE_DIGITS];
    memcpy(t, hiscore_d, SCORE_DIGITS);
    memcpy(hiscore_d, hi_other, SCORE_DIGITS);
    memcpy(hi_other, t, SCORE_DIGITS);
    hi_rush = rush;
}

void hiscore_load(void)
{
}

void hiscore_save(void)
{
}
