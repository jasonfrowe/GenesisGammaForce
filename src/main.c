// Genesis Gamma Force: MegaGammaForce's main.c, its game states and loop.
#include <genesis.h>
#include "bg.h"
#include "boss.h"
#include "bullets.h"
#include "cutscene.h"
#include "enemies.h"
#include "fx.h"
#include "game.h"
#include "hiscore.h"
#include "hud.h"
#include "input.h"
#include "jukebox.h"
#include "music.h"
#include "overlay.h"
#include "pftext.h"
#include "player.h"
#include "score.h"
#include "sfx.h"
#include "shots.h"
#include "sprites.h"
#include "stage.h"
#include "targets.h"
#include "util.h"
#include "vram.h"
#include "weather.h"
#include "rockets.h"
#include "gen/pictures.h"
#include "picture.h"
#include "screen.h"

u16 frame_count;
bool frame_loaded;

/* Frames the game logic overran, for profiling from the emulator. */
volatile u16 lag_frames;
static volatile u16 vint_count;
volatile u16 cpu_load; /* SYS_getCPULoad(), percent, last frame */
volatile u16 cpu_peak; /* the highest since the game began playing */
volatile u8 game_state; /* gstate, for play scripts */
volatile u16 lag_at[8];   /* frame_count at the last 8 lag frames, for play scripts */
/* The line the frame had reached at most, for play scripts: [3] at its start
 * (after the vblank's work), [0] after the game logic, [1] after the text,
 * [2] after the sprite list. 224 and up is the next vblank: a lag frame. */
volatile u8 prof_line[4];
static void prof(u8 k)
{
    u8 v = (u8)GET_VCOUNTER;
    if (v < 224 && v > prof_line[k])
        prof_line[k] = v;
}

/* The line counted from the start of the vblank (0-37), then the display
 * (38-261): the VDP's counter runs 224-234, jumps back to 229, then wraps
 * to 0 for the display (NTSC). */
static u16 line_now(void)
{
    u8 v = (u8)GET_VCOUNTER;
    return v >= 224 ? (u16)(v - 224) : (u16)(v + 38);
}
volatile u16 frame_start_max, frame_end_max; /* lines from the vblank, at most: 262 a frame */

enum
{
    GS_TITLE,
    GS_PLAY,
    GS_RESULTS,
    GS_GAMEOVER,
    /* From here on, screens that aren't the game's (screen.h). */
    GS_CUTSCENE,
    GS_HISCORE,
    GS_JUKEBOX,
};

static u8 gstate;
static u16 gtimer;
static bool paused;
static u16 results_bonus;
volatile u8 difficulty = DIFF_NORMAL;
static u8 hs_table; /* the high score table in play */

/* The title's choices past the stages. */
#define SEL_RUSH STAGE_COUNT
#define SEL_JUKEBOX (STAGE_COUNT + 1)
#define SELS (STAGE_COUNT + 2)
#define TITLE_IDLE 510 /* frames alone before it shows the high scores (the 7800's) */
static u8 scene; /* the cutscene playing: the stage after it, or SCENE_EPILOGUE */
static bool all_clear; /* the results of the last stage, then the ending */

static void vint(void)
{
    vint_count++;
}

static void clear_playfield(void)
{
    for (u8 r = 0; r < HUD_ROWS; r++)
        hud_clear_row(r);
}

static void reset_world(void)
{
    bullets_reset();
    shots_reset();
    enemies_reset();
    fx_reset();
    boss_reset();
    tgt_clear();
    ov_banner_hide();
}

/* A double rule across a panel, between its sections. */
static void rule(u8 col, u8 row)
{
    hud_fill(col, row, 7, GLYPH_HLINE2, HC_BORDER, HC_PANEL);
}

/*
 * The side panels. Big digits, icons, gems and the boss portrait are panel
 * tiles (score.c, player.c, boss.c); MGF's were HUD sprites.
 *
 *   left                    right
 *    1  SCORE                2-3  [weapon icon] LV, progress
 *    2-3  score digits       4-5  weapon name
 *    5  HISCORE              6    SWORD, 7 gauge, 8-9 hyper sign
 *    6-7  high score         10   LIVES, 12 "03 x" and a ship
 *    8  ===                  13   ===
 *    9  CHAIN, 10 x9,        14-15 [portrait] BOSS
 *       11 gems              16   DESTROY, 17 percent
 *    12 BONUS, 13 value      19   core label, 20 its health
 *    14 ===
 *    26 STAGE, 26-27 number
 */
static void draw_labels(void)
{
    hud_frame();
    hud_text(0, 1, "SCORE", HC_CYAN, HC_PANEL);
    hud_text(0, 5, stage_boss_rush ? "RUSH HI" : "HISCORE", HC_CYAN, HC_PANEL);
    rule(0, 8);
    hud_text(0, 9, "CHAIN", HC_CYAN, HC_PANEL);
    hud_text(0, 12, "BONUS", HC_GRAY, HC_PANEL);
    rule(0, 14);
    hud_text(0, 26, "STAGE", HC_GRAY, HC_PANEL);
    /* MGF's gold digit sat at y 204, between rows; rows 26-27 here. */
    hud_gfx(6, 26, (u16)(VT_DIGITS + (stage_num + 1 + 10) * DIGITS_FT), 1, 2, PAL_FIRE);
    hud_text(33, 6, "SWORD", HC_CYAN, HC_PANEL);
    hud_text(33, 10, "LIVES", HC_CYAN, HC_PANEL);
    rule(33, 13);
    score_hud(TRUE);
    player_hud(TRUE);
}

/*
 * The title: AtariGammaForce's concept art, letterboxed, with a GENESIS
 * GAMMA FORCE logo (gen/pictures.h; MGF's title flew over stage 1 with
 * MEGA GAMMA FORCE), and the choices in the band below, on plane A. A
 * whole screen of tiles needs more than the stage's room: the rest go over
 * the panel font, the resident sprites and the overlay, which
 * restore_vram() puts back.
 */
#define TITLE_SPLIT (VT_STAGE_END - VT_SCREEN)
#define TITLE_ROW 22

/* The art every screen of the game expects in VRAM, and PAL1's colours. */
static void load_resident(void)
{
    tiles_dma(font_panel, VT_FONT, FONT_PANEL_TILES);
    PAL_setPalette(PAL_ENEMY, pal_enemy, CPU);
    for (u8 i = 0; i < (u8)(sizeof(resident) / sizeof(resident[0])); i++)
        tiles_dma(resident[i].sh->tiles, resident[i].vt,
                         (u16)(resident[i].sh->frames * resident[i].sh->lay->tiles));
}

/* After the title, or a cutscene with a full-resolution picture: what they
 * borrowed. The display goes off: the next screen turns it on. */
static void restore_vram(void)
{
    VDP_setEnable(FALSE);
    load_resident();
}

/* The title's choices: left and right where a game starts, or the jukebox;
 * up and down how hard it is. */
static void title_stage(void)
{
    char t[] = "<  STAGE 1  >";
    t[9] = (char)('1' + first_stage);
    scr_center(TITLE_ROW, first_stage < STAGE_COUNT ? t : first_stage == SEL_RUSH ? "<  BOSS RUSH  >" : "<  JUKEBOX  >",
               INK_WHITE);
    scr_center(TITLE_ROW + 1, first_stage == SEL_JUKEBOX ? "ALL THE MUSIC" : stage_title(first_stage), INK_AMBER);
    /* Each mode shows its own high score. */
    hs_table = first_stage == SEL_RUSH ? HS_RUSH : difficulty;
    hiscore_select(hs_table);
    static const char *const mode[DIFF_COUNT] = {"EXPERT", "NORMAL", "TEDDY BEAR"};
    char line[] = "TEDDY BEAR    HI 0000000";
    u8 n = 0;
    for (const char *m = mode[difficulty]; *m; m++)
        line[n++] = *m;
    while (n < 14)
        line[n++] = ' ';
    const u8 *hi = hiscore_top(hs_table);
    for (u8 i = 0; i < SCORE_DIGITS; i++)
        line[17 + i] = (char)('0' + hi[i]);
    scr_center(TITLE_ROW + 3, line, INK_WHITE);
}

static void enter_title(void)
{
    gstate = GS_TITLE;
    gtimer = 0;
    stage_boss_rush = FALSE;
    reset_world();
    player_unpaint();
    pft_overlay(FALSE);
    scr_open();
    pic_show(&pic_title, BG_B, 0, 0, VT_SCREEN, TITLE_SPLIT, VT_FONT);
    title_stage();
    scr_show();
    music_play(music_title);
}

/* Start the current stage; score, lives and the chain carry over. */
static void begin_stage(void)
{
    gstate = GS_PLAY;
    gtimer = 0;
    paused = FALSE;
    reset_world();
    clear_playfield();
    bg_reset();
    bg_set_speed(stage->speed);
    player_respawn();
    draw_labels();
    stage_reset();
}

/* Stage n, after its cutscene (none in the boss rush, as it has no story). */
static void enter_stage(u8 n)
{
    if (no_cutscenes || stage_boss_rush) {
        stage_load(n);
        begin_stage();
        return;
    }
    gstate = GS_CUTSCENE;
    scene = n;
    reset_world();
    clear_playfield();
    cutscene_start(n);
}

/* The game is over, one way or the other: its score, then the title. */
static void enter_hiscore(void)
{
    if (no_cutscenes) {
        enter_title();
        return;
    }
    gstate = GS_HISCORE;
    reset_world();
    clear_playfield();
    hiscore_enter(hs_table);
}

static void enter_play(void)
{
    music_stop();
    pft_overlay(FALSE);
    score_reset();
    player_reset();
    stages_done = 0;
    stage_boss_rush = first_stage == SEL_RUSH;
    hs_table = stage_boss_rush ? HS_RUSH : difficulty;
    hiscore_select(hs_table);
    enter_stage(stage_boss_rush ? 0 : first_stage);
}

/* The next stage; the last one again if GAMMA PRIME got away, its story
 * already told. */
static void next_stage(void)
{
    if (stage_is_last()) {
        stage_load(stage_num);
        begin_stage();
    } else {
        stages_done++;
        enter_stage((u8)(stage_num + 1));
    }
}

static void enter_results(void)
{
    gstate = GS_RESULTS;
    gtimer = 0;
    bullets_reset();
    clear_playfield();
    results_bonus = (u16)boss_destruction * 100;
    if (boss_destruction >= 100)
        results_bonus += 10000;
    all_clear = stage_is_last() && !boss_escaped;
    hud_center(4, stage->name, HC_WHITE);
    hud_center(6, boss_escaped ? "BOSS ESCAPED" : "STAGE CLEAR", boss_escaped ? HC_RED : HC_YELLOW);
    hud_text(10, 10, "DESTRUCTION", HC_CYAN, HC_CLEAR);
    hud_u16(23, 10, boss_destruction, 3, HC_WHITE, HC_CLEAR);
    hud_text(26, 10, "%", HC_WHITE, HC_CLEAR);
    hud_text(10, 12, "MAX CHAIN", HC_CYAN, HC_CLEAR);
    hud_u16(23, 12, chain_max, 3, HC_WHITE, HC_CLEAR);
    hud_text(10, 14, "BONUS", HC_CYAN, HC_CLEAR);
    hud_u16(21, 14, results_bonus, 5, HC_YELLOW, HC_CLEAR);
    if (boss_destruction >= 100)
        hud_center(17, "PERFECT DESTRUCTION!", HC_PINK);
    if (boss_escaped && stage_is_last())
        hud_center(17, "GO AFTER IT AGAIN!", HC_PINK);
    /* Victory music for a destroyed boss; the jingle alone when it got away. */
    if (boss_escaped) {
        music_stop();
        sfx_player(SFX_CLEAR, SFX_PRI_TOP);
    } else {
        music_play_once(music_victory);
    }
}

static void enter_gameover(void)
{
    gstate = GS_GAMEOVER;
    gtimer = 0;
    hud_center(13, "GAME OVER", HC_RED);
    music_play_once(music_gameover);
}

static void play_frame(void)
{
    if (in_pressed & IN_START) {
        paused = !paused;
        music_pause(paused);
        if (paused)
            hud_center(16, "PAUSE", HC_WHITE);
        else
            hud_clear_row(16);
    }
    if (paused)
        return;

    u8 scroll = bg_update();
    tgt_clear();
    stage_update(scroll);
    enemies_update(scroll);
    if (stage_phase != SP_CLEAR && enemies_touch())
        player_hit();
    boss_update();
    weather_update();
    rockets_update();
    player_update(stage_phase != SP_CLEAR);
    shots_update();
    bullets_update();
    fx_update(0);
    score_hud(FALSE);
    player_hud(FALSE);
    boss_hud(FALSE);

    if (pl_state == PL_DEAD && pl_lives == 0) {
        if (++gtimer > 120)
            enter_gameover();
    } else if (stage_phase == SP_CLEAR) {
        if (++gtimer > 90)
            enter_results();
    }
}

static void game_frame(void)
{
    switch (gstate) {
    case GS_TITLE:
        gtimer++;
        if (!(gtimer & 31))
            scr_center(TITLE_ROW + 5, (gtimer & 32) ? "" : "PRESS START", INK_AMBER);
        if (in_pressed)
            gtimer = 0;
        if (gtimer > TITLE_IDLE && !no_cutscenes) {
            /* Left alone: the high scores. */
            restore_vram();
            gstate = GS_HISCORE;
            hiscore_attract();
        } else if (in_pressed & (IN_UP | IN_DOWN)) {
            if ((in_pressed & IN_UP) && difficulty > 0)
                difficulty--;
            else if ((in_pressed & IN_DOWN) && difficulty < DIFF_COUNT - 1)
                difficulty++;
            title_stage();
            sfx_player(SFX_LOCK, SFX_PRI_EVENT);
        } else if (in_pressed & (IN_LEFT | IN_RIGHT)) {
            /* The stages, the boss rush, the jukebox. */
            first_stage = (u8)((first_stage + (in_pressed & IN_LEFT ? SELS - 1 : 1)) % SELS);
            title_stage();
            sfx_player(SFX_LOCK, SFX_PRI_EVENT);
        } else if ((in_pressed & (IN_START | IN_FIRE)) && first_stage == SEL_JUKEBOX) {
            restore_vram();
            gstate = GS_JUKEBOX;
            jukebox_start();
        } else if (in_pressed & (IN_START | IN_FIRE)) {
            restore_vram();
            enter_play();
        }
        break;
    case GS_PLAY:
        play_frame();
        break;
    case GS_RESULTS:
        bg_update();
        weather_update();
        enemies_draw();
        player_update(FALSE);
        fx_update(0);
        gtimer++;
        /* Count the bonus into the score. */
        if (results_bonus && gtimer > 60) {
            u16 step = results_bonus > 500 ? 500 : results_bonus;
            score_add(step);
            results_bonus -= step;
            hud_u16(21, 14, results_bonus, 5, HC_YELLOW, HC_CLEAR);
        }
        score_hud(FALSE);
        if (gtimer > 240 && (in_pressed & (IN_START | IN_FIRE))) {
            if (!all_clear) {
                next_stage();
            } else if (gtimer < 0x8000) {
                /* The ending: one more screen, then the title. */
                gtimer = 0x8000;
                clear_playfield();
                hud_center(8, stage_boss_rush ? "BOSS RUSH CLEAR!" : "ALL CLEAR!", HC_YELLOW);
                hud_center(11, "THE GAMMA CORE IS DEAD.", HC_WHITE);
                hud_center(13, "THE SUN BURNS CLEAN.", HC_GRAY);
                hud_center(17, "FINAL SCORE", HC_CYAN);
                hud_digits(16, 19, score_d, SCORE_DIGITS, HC_YELLOW);
                sfx_player(SFX_CLEAR, SFX_PRI_TOP);
            } else if (gtimer > 0x8000 + 120) {
                if (stage_boss_rush || no_cutscenes)
                    enter_hiscore();
                else
                    enter_stage(SCENE_EPILOGUE);
            }
        }
        break;
    case GS_CUTSCENE:
        if (cutscene_update())
            break;
        restore_vram();
        if (scene == SCENE_EPILOGUE) {
            enter_hiscore();
        } else {
            stage_load(scene);
            begin_stage();
        }
        break;
    case GS_GAMEOVER: {
        /* The world carries on without the player, so ground targets
         * stay pinned to the scrolling map. Nothing fires at a dead ship. */
        u8 scroll = bg_update();
        tgt_clear();
        enemies_update(scroll);
        boss_update();
        weather_update();
        shots_update();
        bullets_update();
        fx_update(0);
        gtimer++;
        /* Back to the title when the music ends, or on a button. */
        if (gtimer > 1440 || (gtimer > 90 && (in_pressed & (IN_START | IN_FIRE))))
            enter_hiscore();
        break;
    }
    case GS_HISCORE:
        if (!hiscore_update())
            enter_title();
        break;
    case GS_JUKEBOX:
        if (!jukebox_update())
            enter_title();
        break;
    }
}

int main(bool hard_reset)
{
    (void)hard_reset;
    SYS_disableInts();
    VDP_setScreenWidth320();
    VDP_setPlaneSize(64, 32, TRUE);
    SYS_setVIntCallback(vint);
    SYS_enableInts();

    input_init();
    bg_init();
    hud_init();
    PAL_setPalette(PAL_FIRE, pal_fire, CPU);
    load_resident();
    music_init();
    sfx_init();
    rng_seed((u8)GET_HVCOUNTER);
    hiscore_load();
    enter_title();

    u16 last = vint_count;
    while (TRUE) {
        input_update();
        frame_count++;

        /* MGF's sprites stayed where they were while paused. The list here
         * is rebuilt each frame, so a paused frame keeps the last one's
         * entries and only draws the text again. */
        u8 last_n[SG_COUNT];
        memcpy(last_n, spr_n, sizeof(last_n));
        u16 fs = line_now();
        if (fs > frame_start_max && fs < 200)
            frame_start_max = fs;
        spr_begin();
        prof(3);
        game_frame();
        prof(0);
        if (gstate == GS_PLAY && paused) {
            memcpy(spr_n, last_n, sizeof(last_n));
            spr_n[SG_TEXT] = 0;
        }
        ov_banner_draw();
        pft_draw();
        prof(1);
        spr_end();
        if (gstate != GS_TITLE && gstate < GS_CUTSCENE)
            bg_commit(); /* the title is a picture */
        prof(2);
        u16 fe = line_now();
        if (fe > frame_end_max)
            frame_end_max = fe;
        game_state = gstate;

        /* On some consoles a DMA that starts while the Z80 reads the
         * cartridge fails and stalls the Z80, whose sound chip then holds its
         * notes (MAME doesn't). SGDK can wait a moment (3 lines) before the
         * queue's DMAs to let it off: for the big ones, like a boss's art (a
         * frame's are about 200 bytes), as every frame it costs lag. */
        Z80_setForceDelayDMA(DMA_getQueueTransferSize() > 1024);
        SYS_doVBlankProcess();
        u16 now = vint_count;
        if ((u16)(now - last) > 1 && !frame_loaded) {
            lag_at[lag_frames & 7] = frame_count;
            lag_frames += (u16)(now - last - 1);
        }
        frame_loaded = FALSE;
        last = now;
        cpu_load = SYS_getCPULoad();
        if (cpu_load > cpu_peak && gstate == GS_PLAY && gtimer == 0)
            cpu_peak = cpu_load;
    }
    return 0;
}
