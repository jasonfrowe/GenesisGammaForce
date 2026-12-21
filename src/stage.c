#include "stage.h"
#include "bg.h"
#include "boss.h"
#include "bosses.h"
#include "enemies.h"
#include "game.h"
#include "hud.h"
#include "music.h"
#include "overlay.h"
#include "score.h"
#include "sfx.h"
#include "sprites.h"
#include "vram.h"
#include "weather.h"
#include "rockets.h"

#define N(a) ((u8)(sizeof(a) / sizeof((a)[0])))

/* Stage 9's boss rush: the Spire Warden, the Dune Wyrm, the Halo Station. */
static const u8 rush9[] = {1, 3, 5};

/* MGF's stage_defs. Boss 9 is milestone 3: NULL until then. */
static const stage_def_t stage_defs[] = {
    {
        .gfx = &stage_gfx[0],
        .name = "STAGE 1",
        .title = "SKY FORTRESS",
        .warning = "GAMMA CORE APPROACHING",
        .music = music_stage1,
        .boss_music = music_boss,
        .speed = 160,
        .gspr_n = 8,
        .boss = &boss1,
    },
    {
        .gfx = &stage_gfx[1],
        .name = "STAGE 2",
        .title = "NEON SPIRES",
        .warning = "SPIRE WARDEN APPROACHING",
        .music = music_stage2,
        .boss_music = music_boss,
        .speed = 160,
        .gspr_n = 12,
        .boss = &boss2,
    },
    {
        .gfx = &stage_gfx[2],
        .name = "STAGE 3",
        .title = "IRON TIDE",
        .warning = "BATTLESHIP LEVIATHAN",
        .music = music_stage3,
        .boss_music = music_boss3,
        .speed = 160,
        .gspr_n = 16,
        .boss = &boss3,
    },
    {
        .gfx = &stage_gfx[3],
        .name = "STAGE 4",
        .title = "SCORCHED SANDS",
        .warning = "DUNE WYRM SURFACING",
        .music = music_stage4,
        .boss_music = music_boss4,
        .speed = 160,
        .gspr_n = 12,
        .boss = &boss4,
    },
    {
        .gfx = &stage_gfx[4],
        .name = "STAGE 5",
        .title = "FROZEN STRAIT",
        .warning = "GLACIER CRAWLER ADVANCES", /* MGF: ADVANCING, one letter too many for 24 cells */
        .music = music_stage5,
        .boss_music = music_boss5,
        .speed = 160,
        .gspr_n = 16,
        .blizzard = TRUE,
        .boss = &boss5,
    },
    {
        .gfx = &stage_gfx[5],
        .name = "STAGE 6",
        .title = "ASCENT",
        .warning = "HALO STATION IN ORBIT",
        .music = music_stage6,
        .boss_music = music_boss6,
        .speed = 160,
        .gspr_n = 8,
        .fade_from = 200,
        .fade_to = 1600,
        .boss = &boss6,
    },
    {
        .gfx = &stage_gfx[6],
        .name = "STAGE 7",
        .title = "SEA OF TRANQUILITY",
        .warning = "MASS DRIVER CHARGING",
        .music = music_stage7,
        .boss_music = music_boss7,
        .speed = 160,
        .gspr_n = 12,
        .rockets = TRUE,
        .boss = &boss7,
    },
    {
        .gfx = &stage_gfx[7],
        .name = "STAGE 8",
        .title = "DEEP FIELD",
        .warning = "HIVE MOTHERSHIP AWAKENS",
        .music = music_stage8,
        .boss_music = music_boss8,
        .speed = 160,
        .gspr_n = 8,
        .boss = &boss8,
    },
    {
        .gfx = &stage_gfx[8],
        .name = "STAGE 9",
        .title = "CORONA",
        .warning = "THE GUARDIANS RETURN",
        .final_warning = "GAMMA PRIME IGNITES",
        .music = music_stage9,
        .boss_music = music_final,
        .speed = 160,
        .gspr_n = 8,
        .rush = rush9,
        .rush_n = N(rush9),
    },
};
_Static_assert(N(stage_defs) == STAGE_COUNT, "a stage in the art has no stage_defs entry, or the other way");

#define GROUPS 4
static u8 g_wave[GROUPS], g_left[GROUPS], g_timer[GROUPS], g_x[GROUPS];

u8 stage_phase;
u8 stage_num;
const stage_def_t *stage = &stage_defs[0];
volatile u8 first_stage; /* poked by test scripts */
bool stage_boss_rush;
volatile u8 test_boss;
static u8 next_wave, next_ground;
static u8 rush_i; /* bosses of the rush begun */
static u16 phase_timer;
static u8 msg_timer, popup_timer;
u16 boss_vt[24];
volatile u16 boss_vt_end;
static bool boss_wreck_late[24]; /* this sheet's wreck isn't in VRAM yet */
const sheet_t *const *boss_sheets;
u16 boss_part_vt[BOSS_PARTS_MAX];
static u8 part_frame[BOSS_PARTS_MAX]; /* the frame loaded there */
u16 boss_portrait_vt;
u8 boss_wreck_pal;
u16 logo_vt;

/* The stage's waves and ground units (MGF read them from its bank). */
static const wave_t *waves;
static const ground_t *ground;
static u8 n_waves, n_ground;

/*
 * The boss's sheets go over the sky. A sheet that only one part uses leaves
 * its wrecked copy (the sheet after it) in ROM: the live art is no use once
 * that part is gone, so the wreck replaces it then (boss_wreck_load). With
 * both in VRAM, stages 2 and 5 wouldn't fit. Big guns load the frame they
 * show (boss_frame_load), as PART_STREAM parts do, and a tile boss's hull goes first.
 */
void boss_art_load(u8 n)
{
    const stage_gfx_t *g = stage_defs[n].gfx;
    const boss_def_t *b = stage_defs[n].boss;
    bg_sky_end();
    u8 uses[N(boss_vt)] = {0};
    for (u8 i = 0; i < b->n; i++)
        if (b->parts[i].kind == PK_SPRITE)
            uses[b->parts[i].img]++;
    u16 vt = bg_sky_vt;
    if (g->hull_w)
        vt = bg_layer_load(g, vt);
    u32 streamed = 0; /* sheets whose parts load their own frames */
    for (u8 i = 0; i < BOSS_PARTS_MAX; i++) {
        boss_part_vt[i] = 0;
        part_frame[i] = 0xFF;
        if (i >= b->n || (b->parts[i].kind != PK_TURRET && !(b->parts[i].opt & PART_STREAM)))
            continue;
        u8 t = g->boss_art[b->parts[i].img]->lay->tiles;
        if (t > 4 || (b->parts[i].opt & PART_STREAM)) {
            streamed |= 1UL << b->parts[i].img;
            boss_vt[b->parts[i].img] = vt; /* where a PART_STREAM's wreck goes */
            boss_part_vt[i] = vt;
            vt += t;
        }
    }
    for (u8 k = 0; k < g->boss_art_n && k < N(boss_vt); k++) {
        const sheet_t *sh = g->boss_art[k];
        boss_wreck_late[k] = uses[k] == 1;
        if (k && uses[k - 1] == 1) {
            boss_vt[k] = boss_vt[k - 1];
            continue;
        }
        if (streamed & (1UL << k))
            continue;
        u16 t = (u16)(sh->frames * sh->lay->tiles);
        VDP_loadTileData(sh->tiles, vt, t, DMA_QUEUE);
        boss_vt[k] = vt;
        vt += t;
    }
    boss_sheets = g->boss_art;
    boss_wreck_pal = g->wreck_own ? PAL_BOSS : PAL_ENEMY;
    if (g->portrait) {
        VDP_loadTileData(g->portrait->tiles, vt, g->portrait->lay->tiles, DMA_QUEUE);
        boss_portrait_vt = vt;
        vt += g->portrait->lay->tiles;
    }
    boss_vt_end = vt;
    PAL_setPalette(PAL_BOSS, g->pal_boss, DMA_QUEUE);
}

bool boss_wreck_load(u8 img)
{
    if (!boss_wreck_late[img])
        return TRUE;
    if (!ov_quiet())
        return FALSE;
    const sheet_t *sh = boss_sheets[img + 1];
    VDP_loadTileData(sh->tiles, boss_vt[img], sh->lay->tiles, DMA_QUEUE);
    boss_wreck_late[img] = FALSE;
    return TRUE;
}

void boss_frame_load(u8 part, u8 img, u8 f)
{
    if (part_frame[part] == f || !ov_quiet())
        return;
    const sheet_t *sh = boss_sheets[img];
    u8 t = sh->lay->tiles;
    VDP_loadTileData(sh->tiles + f * t * 8, boss_part_vt[part], t, DMA_QUEUE);
    part_frame[part] = f;
}

void stage_logo_load(void)
{
    const sheet_t *sh = stage_gfx[0].logo;
    logo_vt = bg_sky_vt;
    VDP_loadTileData(sh->tiles, logo_vt, (u16)(sh->frames * sh->lay->tiles), DMA);
    PAL_setPalette(PAL_BOSS, stage_gfx[0].pal_boss, CPU);
}

void stage_load(u8 n)
{
    stage_num = n;
    stage = &stage_defs[n];
    const stage_gfx_t *g = stage->gfx;
    /* MGF drew a black curtain over the playfield while it replaced the
     * art; here the display goes off for the frame instead. */
    VDP_setEnable(FALSE);
    u16 vt = bg_load(g, enemies_art_tiles(g));
    enemies_load(g, vt);
    if (!g->sky_rows)
        PAL_setPalette(PAL_BOSS, g->pal_boss, CPU);
    waves = g->waves;
    ground = g->ground;
    n_waves = g->waves_n;
    n_ground = g->ground_n;
    VDP_setEnable(TRUE);
    frame_loaded = TRUE;
}

const char *stage_title(u8 n)
{
    return n < STAGE_COUNT ? stage_defs[n].title : "ALL NINE BOSSES";
}

/* The bosses of this stage's own rush: none in the boss rush mode. */
static u8 rush_n(void)
{
    return stage_boss_rush ? 0 : stage->rush_n;
}

bool stage_is_last(void)
{
    return stage_num + 1 >= STAGE_COUNT;
}

void stage_message(const char *line1, const char *line2, u8 frames)
{
    hud_clear_row(12);
    hud_clear_row(14);
    if (line1)
        hud_center(12, line1, HC_YELLOW);
    if (line2)
        hud_center(14, line2, HC_WHITE);
    msg_timer = frames;
}

void stage_chain_popup(u16 bonus)
{
    hud_clear_row(20);
    hud_text(11, 20, "CHAIN", HC_CYAN, HC_CLEAR);
    hud_u16(17, 20, bonus, 5, HC_YELLOW, HC_CLEAR);
    popup_timer = 70;
    sfx_player(SFX_CHAIN, SFX_PRI_EVENT);
}

/* "STAGE 2" in big gold letters across the playfield (overlay.c). */
static void banner(bool show)
{
    if (show)
        ov_banner_stage(stage_num);
    else
        ov_banner_hide();
}

/* "WARNING" across the playfield, flashing red and gold. */
static void warning_banner(bool red)
{
    ov_banner_warning(red);
}

void stage_reset(void)
{
    stage_phase = SP_INTRO;
    next_wave = 0;
    next_ground = 0;
    rush_i = 0;
    phase_timer = 0;
    popup_timer = 0;
    weather_reset();
    rockets_reset();
    bg_set_fade(stage->fade_from, stage->fade_to);
    for (u8 i = 0; i < GROUPS; i++)
        g_left[i] = 0;
    stage_message(0, stage->title, 150);
    banner(TRUE);
    if (stage_boss_rush || test_boss) {
        /* Straight to the end of the stage, quiet, and the warning. */
        bg_skip_to_end();
        next_wave = n_waves;
        next_ground = n_ground;
        return;
    }
    music_play(stage->music);
}

static void start_group(u8 w)
{
    for (u8 i = 0; i < GROUPS; i++) {
        if (g_left[i] == 0) {
            g_wave[i] = w;
            g_left[i] = waves[w].count;
            g_timer[i] = 0;
            g_x[i] = waves[w].x;
            return;
        }
    }
}

static void run_groups(void)
{
    for (u8 i = 0; i < GROUPS; i++) {
        if (g_left[i] == 0)
            continue;
        if (g_timer[i]) {
            g_timer[i]--;
            continue;
        }
        const wave_t *w = &waves[g_wave[i]];
        s16 y = w->type == ET_GUNSHIP ? -20 : -12;
        enemy_spawn(w->type, w->color, g_x[i], y, w->param);
        g_x[i] = (u8)(g_x[i] + w->dx);
        g_timer[i] = w->gap;
        g_left[i]--;
    }
}

static void warn(const char *text)
{
    stage_phase = SP_WARNING;
    phase_timer = 0;
    music_stop();
    stage_message(0, text, 200);
    warning_banner(TRUE);
    sfx_enemy(SFX_WARNING, SFX_PRI_TOP);
}

/* The next boss: in a rush, the next of the rush (its art loaded over the
 * last one's), then the stage's own. */
static void begin_boss(void)
{
    u8 n = rush_i < rush_n() ? stage->rush[rush_i] : stage_num;
    stage_phase = SP_BOSS;
    phase_timer = 0;
    if (!stage_defs[n].boss) {
        /* Not ported yet (milestone 3): the stage ends here. */
        boss_destruction = 0;
        boss_escaped = FALSE;
        if (rush_i < rush_n())
            rush_i++;
        stage_phase = rush_i < rush_n() ? SP_RUSH : SP_CLEAR;
        return;
    }
    boss_art_load(n);
    boss_start(stage_defs[n].boss);
    music_play(stage_defs[n].boss_music);
    if (n != stage_num)
        stage_message(0, stage_defs[n].warning, 120);
}

/* A boss of the rush is done: its bonus now, as the results would. */
static void rush_done(void)
{
    static char line[] = "DESTROYED 000%";
    u8 d = boss_destruction;
    line[10] = (char)('0' + d / 100);
    line[11] = (char)('0' + d / 10 % 10);
    line[12] = (char)('0' + d % 10);
    score_add((u16)d * 100 + (d >= 100 ? 10000 : 0));
    stage_message(boss_escaped ? "BOSS ESCAPED" : "BOSS DOWN", line, 150);
    music_stop();
    rush_i++;
    stage_phase = SP_RUSH;
    phase_timer = 0;
}

void stage_update(u8 scroll)
{
    (void)scroll;
    phase_timer++;
    if (msg_timer && --msg_timer == 0) {
        hud_clear_row(12);
        hud_clear_row(14);
        banner(FALSE);
    }
    if (popup_timer && --popup_timer == 0)
        hud_clear_row(20);

    /* Ground units come with the map, whatever the phase. */
    while (next_ground < n_ground) {
        const ground_t *g = &ground[next_ground];
        if (bg_distance + PF_H + 16 < g->y)
            break;
        s16 sy = (s16)(bg_distance + PF_H) - (s16)g->y;
        enemy_spawn(g->type, g->color, g->x, sy, g->param);
        next_ground++;
    }

    switch (stage_phase) {
    case SP_INTRO:
        if (phase_timer > 60) {
            stage_phase = SP_WAVES;
            phase_timer = 0;
        }
        break;
    case SP_WAVES:
        while (next_wave < n_waves && bg_distance >= waves[next_wave].at)
            start_group(next_wave++);
        run_groups();
        if (bg_looping && next_wave >= n_waves)
            warn(stage->warning);
        break;
    case SP_WARNING:
        run_groups();
        if (phase_timer == 100)
            sfx_enemy(SFX_WARNING, SFX_PRI_TOP);
        if ((phase_timer & 15) == 0)
            warning_banner(!(phase_timer & 16));
        if (phase_timer > 200) {
            msg_timer = 0;
            hud_clear_row(12);
            hud_clear_row(14);
            banner(FALSE);
            begin_boss();
        }
        break;
    case SP_BOSS:
        if (boss_done()) {
            if (rush_i < rush_n()) {
                rush_done();
            } else {
                stage_phase = SP_CLEAR;
                phase_timer = 0;
            }
        }
        break;
    case SP_RUSH:
        if (phase_timer > 180) {
            if (rush_i < rush_n())
                begin_boss();
            else
                warn(stage->final_warning);
        }
        break;
    case SP_CLEAR:
        break;
    }
}
