#include "util.h"
#include "jukebox.h"
#include "game.h"
#include "gen/gfx.h"
#include "gen/meters.h"
#include "input.h"
#include "music.h"
#include "screen.h"
#include "sprites.h"

typedef struct
{
    const u8 *music;
    const meter_t *meter;
    const char *name, *line;
} track_t;

/* AtariGammaForce's names (its tools/gen_jukebox.py), and MGF's two jingles. */
static const track_t tracks[] = {
    {music_title, &meter_title, "GENESIS GAMMA FORCE", "TITLE"},
    {music_prologue, &meter_prologue, "SCRAMBLE ORDER", "PROLOGUE"},
    {music_stage1, &meter_stage1, "SKY FORTRESS", "STAGE 1"},
    {music_boss, &meter_boss, "GAMMA CORE", "STAGE 1 AND 2 BOSS"},
    {music_briefing, &meter_briefing, "SECTOR ALERT", "BRIEFING"},
    {music_stage2, &meter_stage2, "NEON SPIRES", "STAGE 2"},
    {music_stage3, &meter_stage3, "IRON TIDE", "STAGE 3"},
    {music_boss3, &meter_boss3, "LEVIATHAN", "STAGE 3 BOSS"},
    {music_stage4, &meter_stage4, "SCORCHED SANDS", "STAGE 4"},
    {music_boss4, &meter_boss4, "DUNE WYRM", "STAGE 4 BOSS"},
    {music_stage5, &meter_stage5, "FROZEN STRAIT", "STAGE 5"},
    {music_boss5, &meter_boss5, "GLACIER CRAWLER", "STAGE 5 BOSS"},
    {music_actbreak, &meter_actbreak, "BREAKING THE TETHER", "ACT BREAK"},
    {music_stage6, &meter_stage6, "ASCENT", "STAGE 6"},
    {music_boss6, &meter_boss6, "HALO STATION", "STAGE 6 BOSS"},
    {music_stage7, &meter_stage7, "SEA OF TRANQUILITY", "STAGE 7"},
    {music_boss7, &meter_boss7, "MASS DRIVER", "STAGE 7 BOSS"},
    {music_stage8, &meter_stage8, "DEEP FIELD", "STAGE 8"},
    {music_boss8, &meter_boss8, "HIVE MOTHERSHIP", "STAGE 8 BOSS"},
    {music_stage9, &meter_stage9, "CORONA", "STAGE 9"},
    {music_final, &meter_final, "GAMMA PRIME", "FINAL BOSS"},
    {music_epilogue, &meter_epilogue, "A QUIET SUN", "EPILOGUE"},
    {music_victory, &meter_victory, "VICTORY", "BOSS DESTROYED"},
    {music_gameover, &meter_gameover, "FALLEN PILOT", "GAME OVER"},
};
#define TRACKS ((u8)(sizeof(tracks) / sizeof(tracks[0])))

/*
 *    1-2   JUKEBOX, a ship either side      13    playing or stopped
 *    4     the stripe                       15-16 the chorus line
 *    6     the track's number               18-23 the meters, a voice a row
 *    8-9   its name                         25-26 the buttons
 *    11    what it is
 */
#define VT_BAR VT_SCREEN /* METER_VOICES sets of 9: 0-8 pixels filled */
#define VT_DANCERS (VT_BAR + METER_VOICES * 9)
#define VT_LOGO VT_OVERLAY
#define VT_NAME (VT_OVERLAY + 7 * 4)
#define PAL_LOGO PAL2
#define PAL_BARS PAL3
#define BAR_ROW 18
#define BAR_CELLS 13 /* each way from the middle */
#define BAR_MAX (BAR_CELLS * 8)

static const char *const voice_name[METER_VOICES] = {"LEAD", "ARP", "BASS", "PAD", "DRUMS", "HATS"};
/* How fast each meter falls, pixels a frame. */
static const u8 fall[METER_VOICES] = {3, 5, 3, 1, 5, 9};
enum
{
    LEAD,
    ARP,
    BASS,
    PAD,
    DRUMS,
};

/* The bars' colours, light then dark. */
static const u16 bar_pal[16] = {
    0,
    RGB3_3_3_TO_VDPCOLOR(7, 3, 5), RGB3_3_3_TO_VDPCOLOR(3, 6, 7), RGB3_3_3_TO_VDPCOLOR(2, 4, 7),
    RGB3_3_3_TO_VDPCOLOR(3, 7, 3), RGB3_3_3_TO_VDPCOLOR(7, 6, 2), RGB3_3_3_TO_VDPCOLOR(7, 4, 1),
    0,
    RGB3_3_3_TO_VDPCOLOR(5, 1, 3), RGB3_3_3_TO_VDPCOLOR(1, 4, 5), RGB3_3_3_TO_VDPCOLOR(1, 2, 5),
    RGB3_3_3_TO_VDPCOLOR(1, 5, 1), RGB3_3_3_TO_VDPCOLOR(5, 4, 0), RGB3_3_3_TO_VDPCOLOR(5, 2, 0),
};
/* JUKEBOX steps through these on each drum hit: light, middle, dark. */
static const u16 hues[6][3] = {
    {RGB3_3_3_TO_VDPCOLOR(7, 6, 2), RGB3_3_3_TO_VDPCOLOR(7, 5, 1), RGB3_3_3_TO_VDPCOLOR(7, 3, 0)},
    {RGB3_3_3_TO_VDPCOLOR(7, 5, 5), RGB3_3_3_TO_VDPCOLOR(7, 3, 4), RGB3_3_3_TO_VDPCOLOR(6, 1, 3)},
    {RGB3_3_3_TO_VDPCOLOR(6, 5, 7), RGB3_3_3_TO_VDPCOLOR(5, 3, 7), RGB3_3_3_TO_VDPCOLOR(4, 1, 6)},
    {RGB3_3_3_TO_VDPCOLOR(5, 6, 7), RGB3_3_3_TO_VDPCOLOR(3, 5, 7), RGB3_3_3_TO_VDPCOLOR(1, 3, 7)},
    {RGB3_3_3_TO_VDPCOLOR(5, 7, 7), RGB3_3_3_TO_VDPCOLOR(2, 6, 6), RGB3_3_3_TO_VDPCOLOR(0, 4, 5)},
    {RGB3_3_3_TO_VDPCOLOR(5, 7, 5), RGB3_3_3_TO_VDPCOLOR(3, 6, 2), RGB3_3_3_TO_VDPCOLOR(1, 5, 1)},
};

/* The chorus line: each moves with a voice, the halves mirrored. */
static const struct
{
    u8 type, voice;
    s16 x;
} chorus[6] = {
    {ET_DART, LEAD, 56},   {ET_SAUCER, BASS, 92}, {ET_DRONE, DRUMS, 128},
    {ET_DRONE, DRUMS, 176}, {ET_SAUCER, BASS, 212}, {ET_DART, LEAD, 248},
};
static u16 dancer_vt[ET_COUNT];

static u8 track;
static bool playing, started; /* started: the driver's clock is this track's */
static u16 next_ev, ev_at;    /* the next pair, and the frame of the last one */
static u8 level[METER_VOICES], drawn[METER_VOICES];
static u8 hue, step;
static u8 clock;
volatile u8 jukebox_track; /* for play scripts */

static void show(void)
{
    const track_t *t = &tracks[track];
    char s[] = "TRACK 00 OF 00";
    u8 n = (u8)(track + 1);
    s[6] = (char)('0' + n / 10);
    s[7] = (char)('0' + n % 10);
    s[12] = (char)('0' + TRACKS / 10);
    s[13] = (char)('0' + TRACKS % 10);
    scr_center(6, s, INK_AMBER);
    scr_clear(8, 2);
    scr_big((u8)(20 - strlen(t->name)), 8, t->name, INK_WHITE, PAL_FIRE, VT_NAME);
    scr_center(11, t->line, INK_AMBER);
    scr_center(13, playing ? "PLAYING" : "STOPPED", INK_WHITE);
    jukebox_track = track;
    frame_loaded = TRUE;
}

static void play(void)
{
    playing = TRUE;
    started = FALSE;
    next_ev = 0;
    ev_at = 0;
    music_stop();
    music_play(tracks[track].music);
}

static void set_hue(void)
{
    /* The big letters' entries: 8 lit, 5 and 4 below (screen.c). */
    PAL_setColor(PAL_LOGO * 16 + 8, hues[hue][0]);
    PAL_setColor(PAL_LOGO * 16 + 5, hues[hue][1]);
    PAL_setColor(PAL_LOGO * 16 + 4, hues[hue][2]);
}

void jukebox_start(void)
{
    track = 0;
    playing = FALSE;
    hue = step = clock = 0;
    memset(level, 0, sizeof(level));
    memset(drawn, 0, sizeof(drawn));
    music_stop();

    scr_open();
    for (u8 v = 0; v < METER_VOICES; v++)
        for (u8 w = 0; w <= 8; w++) {
            u32 t[8];
            for (u8 y = 0; y < 8; y++) {
                u32 c = (u32)(y < 4 ? v + 1 : v + 8) * 0x11111111;
                t[y] = y == 7 || !w ? 0 : c << (32 - w * 4);
            }
            VDP_loadTileData(t, (u16)(VT_BAR + v * 9 + w), 1, CPU);
        }
    u16 vt = VT_DANCERS;
    memset(dancer_vt, 0, sizeof(dancer_vt));
    static const u8 want[ET_COUNT] = {[ET_DART] = COL_RED, [ET_SAUCER] = COL_BLUE, [ET_DRONE] = COL_YELLOW};
    for (u8 k = 0; k < ENEMY_ART_N; k++) {
        const enemy_art_t *a = &enemy_art[k];
        if ((a->type != ET_DART && a->type != ET_SAUCER && a->type != ET_DRONE) || a->color != want[a->type])
            continue;
        dancer_vt[a->type] = vt;
        tiles_dma(a->sh->tiles, vt, 2 * 4); /* two frames of 16x16 */
        vt += 2 * 4;
    }
    PAL_setPalette(PAL_BARS, bar_pal, CPU);
    set_hue();
    scr_big(13, 1, "JUKEBOX", INK_WHITE, PAL_LOGO, VT_LOGO);
    scr_stripe(4);
    for (u8 v = 0; v < METER_VOICES; v++)
        scr_text(1, (u8)(BAR_ROW + v), voice_name[v], INK_WHITE);
    scr_center(25, "LEFT, RIGHT: TRACK   A: PLAY OR STOP", INK_WHITE);
    scr_center(26, "B: BACK TO THE TITLE", INK_WHITE);
    show();
    scr_show();
}

/* What the music struck up to now. Returns FALSE when the track has ended. */
static bool listen(void)
{
    const meter_t *m = tracks[track].meter;
    u32 now = XGM2_getElapsed();
    if (!started) {
        /* Until the driver takes the new track up, its clock is the last one's. */
        if (now > 30)
            return TRUE;
        started = TRUE;
    }
    if (now >= m->frames)
        return FALSE;
    while (next_ev < m->n) {
        const u8 *e = &m->ev[(u32)next_ev * 2];
        if ((u32)ev_at + e[0] > now)
            break;
        ev_at += e[0];
        next_ev++;
        for (u8 v = 0; v < METER_VOICES; v++)
            if (e[1] & (1 << v))
                level[v] = BAR_MAX;
        if (e[1] & (1 << DRUMS)) {
            step ^= 1;
            hue = (u8)(hue == 5 ? 0 : hue + 1);
            set_hue();
        }
    }
    return TRUE;
}

/* A bar out from the middle both ways; its left half is the right mirrored. */
static void draw_bar(u8 v)
{
    if (level[v] == drawn[v])
        return;
    drawn[v] = level[v];
    u16 c[BAR_CELLS * 2];
    u16 at = TILE_ATTR_FULL(PAL_BARS, FALSE, FALSE, FALSE, VT_BAR + v * 9);
    s16 left = level[v];
    for (u8 k = 0; k < BAR_CELLS; k++, left -= 8) {
        u8 w = (u8)(left >= 8 ? 8 : left > 0 ? left : 0);
        c[BAR_CELLS + k] = (u16)(at + w);
        c[BAR_CELLS - 1 - k] = (u16)((at + w) | TILE_ATTR_HFLIP_MASK);
    }
    VDP_setTileMapDataRow(BG_A, c, (u16)(BAR_ROW + v), 20 - BAR_CELLS + 1, BAR_CELLS * 2, DMA_QUEUE_COPY);
}

static void dance(void)
{
    /* The ships swing out with the bass. */
    s16 out = level[BASS] >> 2;
    u16 ship = TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE, VT_PLAYER);
    u16 flame = TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE, VT_FLAME + ((clock >> 1) & 3) * FLAME_FT);
    for (u8 k = 0; k < 2; k++) {
        s16 x = k ? 224 + out : 72 - out;
        s16 y = (s16)(4 + (((clock >> 4) + k) & 1));
        spr_add(SG_PLAYER, x, y, SPRITE_SIZE(3, 3), ship);
        spr_add(SG_PLAYER, (s16)(x + 4), (s16)(y + 21), SPRITE_SIZE(1, 1), flame);
        spr_add(SG_PLAYER, (s16)(x + 11), (s16)(y + 21), SPRITE_SIZE(1, 1), flame);
    }
    for (u8 k = 0; k < 6; k++) {
        s16 d = level[chorus[k].voice] >> 3;
        u8 s = (u8)(step ^ (k >= 3));
        spr_add(SG_ENEMY, (s16)(chorus[k].x + (s ? d : -d)), (s16)(120 - (level[chorus[k].voice] >> 4)),
                SPRITE_SIZE(2, 2), TILE_ATTR_FULL(PAL_ENEMY, FALSE, FALSE, FALSE,
                                                 dancer_vt[chorus[k].type] + (step ? 4 : 0)));
    }
}

bool jukebox_update(void)
{
    clock++;
    if (in_pressed & (IN_B | IN_START)) {
        music_stop();
        return FALSE;
    }
    if (in_pressed & (IN_LEFT | IN_RIGHT)) {
        track = (u8)((track + (in_pressed & IN_LEFT ? TRACKS - 1 : 1)) % TRACKS);
        if (playing)
            play();
        show();
    } else if (in_pressed & (IN_FIRE & ~IN_B)) {
        if (playing) {
            playing = FALSE;
            music_stop();
        } else {
            play();
        }
        show();
    } else if (playing && !listen()) {
        /* Played to its end: the next. */
        track = (u8)((track + 1) % TRACKS);
        play();
        show();
    }
    for (u8 v = 0; v < METER_VOICES; v++) {
        level[v] = level[v] > fall[v] ? (u8)(level[v] - fall[v]) : 0;
        draw_bar(v);
    }
    dance();
    return TRUE;
}
