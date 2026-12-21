#include "hiscore.h"
#include "game.h"
#include "input.h"
#include "music.h"
#include "score.h"
#include "screen.h"
#include "sfx.h"

#define ENTRIES 5
#define INITIALS 3
#define LETTERS 27 /* A-Z, and a space */
#define SHOW 300   /* frames a table shows; after an entry, twice that */

typedef struct
{
    u8 score[SCORE_DIGITS];
    u8 name[INITIALS]; /* 0-25, 26 a space */
} entry_t;

static entry_t table[HS_TABLES][ENTRIES];

/* AtariGammaForce's. */
static const entry_t defaults[ENTRIES] = {
    {{0, 1, 0, 0, 0, 0, 0}, {'M' - 'A', 'A' - 'A', 'Y' - 'A'}},
    {{0, 0, 8, 0, 0, 0, 0}, {'N' - 'A', 'A' - 'A', 'T' - 'A'}},
    {{0, 0, 6, 0, 0, 0, 0}, {'E' - 'A', 'D' - 'A', 'C' - 'A'}},
    {{0, 0, 4, 0, 0, 0, 0}, {'S' - 'A', 'O' - 'A', 'L' - 'A'}},
    {{0, 0, 2, 0, 0, 0, 0}, {'G' - 'A', 'F' - 'A', 'X' - 'A'}},
};

static const char *const table_name[HS_TABLES] = {"EXPERT", "NORMAL", "TEDDY BEAR", "BOSS RUSH"};

/*
 * The battery RAM: a mark, the tables a byte a digit or letter, and a sum. If
 * the mark, the sum or a byte is wrong (a new cartridge, a flat battery) the
 * defaults stand; nothing is written until a score is entered.
 */
static const u8 mark[4] = {'G', 'G', 'F', '1'};

static u16 sum(void)
{
    const u8 *b = (const u8 *)table;
    u16 s = 0x5A5A;
    for (u16 i = 0; i < sizeof(table); i++)
        s = (u16)((s << 1) + (s >> 15) + b[i]);
    return s;
}

void hiscore_load(void)
{
    bool ok = TRUE;
    u8 *b = (u8 *)table;
    SRAM_enableRO();
    for (u8 i = 0; i < sizeof(mark); i++)
        ok &= SRAM_readByte(i) == mark[i];
    for (u16 i = 0; i < sizeof(table); i++)
        b[i] = SRAM_readByte(sizeof(mark) + i);
    u16 s = (u16)(SRAM_readByte(sizeof(mark) + sizeof(table)) << 8) | SRAM_readByte(sizeof(mark) + sizeof(table) + 1);
    SRAM_disable();
    ok &= s == sum();
    for (u8 t = 0; t < HS_TABLES; t++)
        for (u8 e = 0; e < ENTRIES; e++) {
            for (u8 i = 0; i < SCORE_DIGITS; i++)
                ok &= table[t][e].score[i] < 10;
            for (u8 i = 0; i < INITIALS; i++)
                ok &= table[t][e].name[i] < LETTERS;
        }
    if (!ok)
        for (u8 t = 0; t < HS_TABLES; t++)
            memcpy(table[t], defaults, sizeof(defaults));
}

static void save(void)
{
    const u8 *b = (const u8 *)table;
    u16 s = sum();
    SRAM_enable();
    for (u16 i = 0; i < sizeof(table); i++)
        SRAM_writeByte(sizeof(mark) + i, b[i]);
    SRAM_writeByte(sizeof(mark) + sizeof(table), (u8)(s >> 8));
    SRAM_writeByte(sizeof(mark) + sizeof(table) + 1, (u8)s);
    for (u8 i = 0; i < sizeof(mark); i++)
        SRAM_writeByte(i, mark[i]);
    SRAM_disable();
}

const u8 *hiscore_top(u8 t)
{
    return table[t][0].score;
}

/*
 *    1-2  HIGH SCORES       6    THE GAMMA FORCE // TOP PILOTS
 *    3-4  the table's name  8 on five entries, a blank row between
 *    5    the stripe        24   the prompt
 */
#define ROW0 8
#define PLACE_COL 7
#define NAME_COL 11
#define SCORE_COL 19
#define CELLS (1 + INITIALS + SCORE_DIGITS) /* big letters an entry */

static u8 shown;    /* the table on the screen */
static s8 entering; /* the entry whose initials are going in, or -1 */
static u8 cursor;
static bool attract;
static u16 timer;
static u8 repeat;
static u8 last_name[INITIALS]; /* the next entry starts from the last one's */

static u16 cell_vt(u8 e, u8 k)
{
    return (u16)(VT_SCREEN + (e * CELLS + k) * 4);
}

static void put_letter(u8 e, u8 i, bool blank)
{
    u8 n = table[shown][e].name[i];
    char s[2] = {(char)(blank ? '_' : n < 26 ? 'A' + n : ' '), 0};
    scr_big((u8)(NAME_COL + i * 2), (u8)(ROW0 + e * 3), s, e == entering ? INK_WHITE : INK_AMBER, PAL_FIRE,
            cell_vt(e, (u8)(1 + i)));
}

static void put_table(void)
{
    /* Centred: two columns a letter. */
    scr_clear(3, 2);
    scr_big((u8)(20 - strlen(table_name[shown])), 3, table_name[shown], INK_WHITE, PAL_FIRE, VT_OVERLAY + 11 * 4);
    for (u8 e = 0; e < ENTRIES; e++) {
        ink_t ink = e == entering ? INK_WHITE : INK_AMBER;
        char s[SCORE_DIGITS + 1];
        s[0] = (char)('1' + e);
        s[1] = 0;
        scr_big(PLACE_COL, (u8)(ROW0 + e * 3), s, INK_WHITE, PAL_FIRE, cell_vt(e, 0));
        for (u8 i = 0; i < INITIALS; i++)
            put_letter(e, i, FALSE);
        /* No zeros in front. */
        bool lead = TRUE;
        for (u8 i = 0; i < SCORE_DIGITS; i++) {
            u8 d = table[shown][e].score[i];
            if (d || i == SCORE_DIGITS - 1)
                lead = FALSE;
            s[i] = (char)(lead ? ' ' : '0' + d);
        }
        s[SCORE_DIGITS] = 0;
        scr_big(SCORE_COL, (u8)(ROW0 + e * 3), s, ink, PAL_FIRE, cell_vt(e, 1 + INITIALS));
    }
}

static void open(void)
{
    timer = 0;
    scr_open();
    scr_big(9, 1, "HIGH SCORES", INK_AMBER, PAL_FIRE, VT_OVERLAY);
    scr_stripe(5);
    scr_center(6, "THE GAMMA FORCE // TOP PILOTS", INK_WHITE);
    put_table();
    if (entering >= 0) {
        scr_center(23, "NEW HIGH SCORE!", INK_AMBER);
        scr_center(25, "UP AND DOWN CHOOSE A LETTER", INK_WHITE);
        scr_center(26, "A LOCKS IT IN   B GOES BACK", INK_WHITE);
    }
    scr_show();
    music_play(music_title);
}

void hiscore_enter(u8 t)
{
    attract = FALSE;
    shown = t;
    entering = -1;
    cursor = 0;
    repeat = 0;
    for (u8 e = 0; e < ENTRIES; e++)
        if (digits_above(score_d, table[t][e].score)) {
            for (u8 k = ENTRIES - 1; k > e; k--)
                table[t][k] = table[t][k - 1];
            memcpy(table[t][e].score, score_d, SCORE_DIGITS);
            memcpy(table[t][e].name, last_name, INITIALS);
            entering = (s8)e;
            break;
        }
    open();
}

void hiscore_attract(void)
{
    attract = TRUE;
    entering = -1;
    shown = 0;
    open();
}

/* Up and down go through the letters, repeating while held. */
static bool initials(void)
{
    u8 e = (u8)entering;
    u8 *n = &table[shown][e].name[cursor];
    if (in_held & (IN_UP | IN_DOWN)) {
        if (in_pressed & (IN_UP | IN_DOWN))
            repeat = 1;
        if (--repeat == 0) {
            repeat = in_pressed & (IN_UP | IN_DOWN) ? 20 : 6;
            if (in_held & IN_UP)
                *n = (u8)(*n + 1 < LETTERS ? *n + 1 : 0);
            else
                *n = (u8)(*n ? *n - 1 : LETTERS - 1);
            timer = 0;
            put_letter(e, cursor, FALSE);
        }
    } else {
        repeat = 1;
    }
    /* The letter blinks. */
    if ((timer & 15) == 0)
        put_letter(e, cursor, (timer & 16) != 0);

    if (in_pressed & (IN_B | IN_LEFT)) {
        if (cursor) {
            put_letter(e, cursor, FALSE);
            cursor--;
            timer = 15;
        }
    } else if (in_pressed & (IN_START | IN_FIRE | IN_RIGHT)) {
        put_letter(e, cursor, FALSE);
        sfx_player(SFX_LOCK, SFX_PRI_EVENT);
        timer = 15;
        if (++cursor == INITIALS)
            return FALSE;
    }
    return TRUE;
}

bool hiscore_update(void)
{
    if (entering >= 0) {
        if (!initials()) {
            memcpy(last_name, table[shown][(u8)entering].name, INITIALS);
            save();
            entering = -1;
            timer = 0;
            scr_clear(23, 4);
            sfx_player(SFX_LEVELUP, SFX_PRI_TOP);
            return TRUE;
        }
        timer++;
        return TRUE;
    }
    if (in_pressed & (IN_START | IN_FIRE))
        return FALSE;
    if (++timer < (attract ? SHOW : 2 * SHOW))
        return TRUE;
    if (!attract || ++shown == HS_TABLES)
        return FALSE;
    timer = 0;
    put_table();
    frame_loaded = TRUE;
    return TRUE;
}
