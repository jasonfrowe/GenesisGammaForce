// Genesis Gamma Force. Milestone 1: the engine. A test flight over stage 1:
// the ground scrolling between the HUD panels, the ship flying with
// MegaGammaForce's movement, and the counters the play scripts read.
#include <genesis.h>
#include "bg.h"
#include "game.h"
#include "gen/gfx.h"
#include "hud.h"
#include "input.h"
#include "sprites.h"
#include "vram.h"

u16 frame_count;
volatile u16 lag_frames;
static volatile u16 vint_count;
volatile u16 cpu_load; /* SYS_getCPULoad(), percent, last frame */
volatile u16 cpu_peak; /* the highest since the game loop began */

/* Test hook: a play script pokes a count of dummy 8x8 sprites to draw, in
 * rows of 24 across the playfield, to load the sprite list. */
volatile u8 test_sprites;
/* Test hook: a play script pokes test_stage (0-based), then test_reload
 * to 1, to fly over that stage from its start. */
volatile u8 test_stage;
volatile u8 test_reload;

/* The ship, as MegaGammaForce's player.c moves it (12.4 fixed point). */
static s16 pl_x, pl_y;
static s8 bank;
#define X_MIN Q4(10)
#define X_MAX Q4(PF_W - 10)
#define Y_MIN Q4(16)
#define Y_MAX Q4(PF_H - 14)

static void vint(void)
{
    vint_count++;
}

static void load_art(void)
{
    PAL_setPalette(PAL_FIRE, pal_fire, CPU);
    PAL_setPalette(PAL_ENEMY, pal_enemy, CPU);
    VDP_loadTileData(spr_player, VT_SPR_PLAYER, SPR_PLAYER_TILES, CPU);
    VDP_loadTileData(spr_flame, VT_SPR_FLAME, SPR_FLAME_TILES, CPU);
}

/* MegaGammaForce's panel labels (main.c draw_labels), on 28 rows. */
static void draw_labels(void)
{
    hud_frame();
    hud_text(0, 1, "SCORE", HC_CYAN);
    hud_text(0, 2, "0000000", HC_WHITE);
    hud_text(0, 5, "HISCORE", HC_CYAN);
    hud_text(0, 6, "0000000", HC_WHITE);
    hud_fill(0, 8, 7, GLYPH_HLINE2, HC_BORDER);
    hud_text(0, 9, "CHAIN", HC_CYAN);
    hud_text(0, 12, "BONUS", HC_GRAY);
    hud_fill(0, 14, 7, GLYPH_HLINE2, HC_BORDER);
    hud_text(0, 25, "STAGE", HC_GRAY);
    hud_text(6, 25, "1", HC_YELLOW);
    hud_text(33, 2, "VULCAN", HC_WHITE);
    hud_text(33, 6, "SWORD", HC_CYAN);
    hud_fill(33, 7, 6, GLYPH_DOT, HC_GRAY);
    hud_text(33, 10, "LIVES", HC_CYAN);
    hud_text(33, 12, "03", HC_WHITE);
    hud_fill(33, 13, 7, GLYPH_HLINE2, HC_BORDER);
}

static void player_reset(void)
{
    pl_x = Q4(PF_W / 2);
    pl_y = Q4(PF_H - 30);
    bank = 0;
}

static void player_update(void)
{
    u16 held = in_held;
    u16 w = held & IN_FIRE;
    s16 sp = w ? ((held & IN_SWORD) ? 18 : 24) : 32;
    s16 dx = 0, dy = 0;
    if (held & IN_LEFT)
        dx = -sp;
    if (held & IN_RIGHT)
        dx = sp;
    if (held & IN_UP)
        dy = -sp;
    if (held & IN_DOWN)
        dy = sp;
    if (dx && dy) {
        dx = (s16)((dx * 3) >> 2);
        dy = (s16)((dy * 3) >> 2);
    }
    pl_x += dx;
    pl_y += dy;
    if (pl_x < X_MIN)
        pl_x = X_MIN;
    if (pl_x > X_MAX)
        pl_x = X_MAX;
    if (pl_y < Y_MIN)
        pl_y = Y_MIN;
    if (pl_y > Y_MAX)
        pl_y = Y_MAX;
    if (dx < 0 && bank > -10)
        bank--;
    else if (dx > 0 && bank < 10)
        bank++;
    else if (dx == 0 && bank)
        bank += bank > 0 ? -1 : 1;
}

static void player_draw(void)
{
    s16 sx = (s16)(PF_X + (pl_x >> 4) - 12), sy = (s16)((pl_y >> 4) - 12);
    u8 ab = (u8)(bank < 0 ? -bank : bank);
    u8 f = ab < 4 ? 0 : (ab < 9 ? 1 : 2);
    bool flip = bank < 0;
    spr_add(SG_PLAYER, sx, sy, SPRITE_SIZE(3, 3),
            TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, flip, VT_SPR_PLAYER + f * 9));
    static const s8 flame_l[3] = {4, 5, 6}, flame_r[3] = {11, 10, 9};
    u8 ff = (u8)((frame_count >> 1) & 3);
    for (u8 k = 0; k < 2; k++) {
        s16 off = k ? flame_r[f] : flame_l[f];
        if (flip) /* mirrored frames: the flames swap sides */
            off = (s16)(23 - 7 - (k ? flame_l[f] : flame_r[f]));
        spr_add(SG_PLAYER, (s16)(sx + off), (s16)(sy + 21), SPRITE_SIZE(1, 1),
                TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE, VT_SPR_FLAME + ((ff + k * 2) & 3)));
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
    load_art();
    hud_init();
    bg_init();
    bg_load(&stage_gfx[0]);
    bg_set_speed(160); /* stage 1's speed */
    draw_labels();
    player_reset();

    u16 last = vint_count;
    while (TRUE) {
        if (test_reload) {
            test_reload = 0;
            u8 st = test_stage < STAGE_COUNT ? test_stage : 0;
            char num[2] = {(char)('1' + st), 0};
            bg_load(&stage_gfx[st]);
            bg_set_speed(160);
            hud_text(6, 25, num, HC_YELLOW);
        }
        input_update();
        bg_update();
        player_update();

        spr_begin();
        player_draw();
        for (u8 i = 0, col = 0, y = 40; i < test_sprites; i++) {
            spr_add(i < 64 ? SG_BULLET : SG_FX, (s16)(PF_X + col * 8), y, SPRITE_SIZE(1, 1),
                    TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE, VT_SPR_FLAME + (i & 3)));
            if (++col == 24) {
                col = 0;
                y += 12;
            }
        }
        spr_end();
        bg_commit();
        frame_count++;

        SYS_doVBlankProcess();
        u16 now = vint_count;
        if ((u16)(now - last) > 1)
            lag_frames += (u16)(now - last - 1);
        last = now;
        cpu_load = SYS_getCPULoad();
        if (cpu_load > cpu_peak && frame_count > 30) /* past the start's loading */
            cpu_peak = cpu_load;
    }
    return 0;
}
