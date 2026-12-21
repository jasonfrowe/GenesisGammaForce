#include "overlay.h"
#include "game.h"
#include "sprites.h"
#include "vram.h"

u8 ov_owner;
static u8 banner_kind; /* 0 none, 1 stage, 2 warning in gold, 3 in red */
static u8 loaded_a = 0xFF, loaded_b = 0xFF;
static u16 loaded_at; /* the frame the hyper sword last loaded art */

bool ov_claim(u8 who)
{
    if (ov_owner == who)
        return TRUE;
    if (ov_owner == OV_FREE || (who == OV_HYPER && ov_owner == OV_BANNER)) {
        if (ov_owner == OV_BANNER)
            banner_kind = 0;
        ov_owner = who;
        loaded_a = loaded_b = 0xFF;
        return TRUE;
    }
    return FALSE;
}

void ov_release(u8 who)
{
    if (ov_owner == who)
        ov_owner = OV_FREE;
}

void ov_banner_stage(u8 stage_num)
{
    if (!ov_claim(OV_BANNER))
        return;
    banner_kind = 1;
    VDP_loadTileData(spr_banner, VT_OVERLAY, BANNER_FT, DMA_QUEUE);
    VDP_loadTileData(spr_bannernum + stage_num * BANNERNUM_FT * 8, VT_OVERLAY + BANNER_FT, BANNERNUM_FT, DMA_QUEUE);
}

void ov_banner_warning(bool red)
{
    if (!ov_claim(OV_BANNER))
        return;
    banner_kind = red ? 3 : 2;
    VDP_loadTileData(red ? spr_warn_red : spr_warn_gold, VT_OVERLAY, WARN_GOLD_FT, DMA_QUEUE);
}

void ov_banner_hide(void)
{
    banner_kind = 0;
    ov_release(OV_BANNER);
}

void ov_banner_draw(void)
{
    if (ov_owner != OV_BANNER || !banner_kind)
        return;
    if (banner_kind == 1) {
        /* 128 + 8 + 32 pixels wide, centered over the stage's name. */
        s16 x = PF_X + (PF_W - 168) / 2;
        u16 attr = TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE, VT_OVERLAY);
        spr_put(SG_TEXT, x, 62, &lay_128x32, attr, FALSE);
        spr_put(SG_TEXT, (s16)(x + 136), 62, &lay_32x32, (u16)(attr + BANNER_FT), FALSE);
    } else {
        s16 x = PF_X + (PF_W - 176) / 2;
        spr_put(SG_TEXT, x, 62, &lay_192x32, TILE_ATTR_FULL(banner_kind == 2 ? PAL_FIRE : PAL_ENEMY, FALSE, FALSE,
                                                             FALSE, VT_OVERLAY), FALSE);
    }
}

bool ov_quiet(void)
{
    return ov_owner != OV_HYPER || (u16)(frame_count - loaded_at) == 1;
}

bool ov_hyper(u8 sword_frame, u8 beam_frame, u16 *sword, u16 *beam)
{
    if (!ov_claim(OV_HYPER))
        return FALSE;
    *sword = VT_OVERLAY;
    *beam = VT_OVERLAY + HYPER_FT;
    if (sword_frame != loaded_a) {
        loaded_a = sword_frame;
        loaded_at = frame_count;
        VDP_loadTileData(spr_hyper + sword_frame * HYPER_FT * 8, VT_OVERLAY, HYPER_FT, DMA_QUEUE);
    }
    if (beam_frame != loaded_b) {
        loaded_b = beam_frame;
        VDP_loadTileData(spr_beam + beam_frame * BEAM_FT * 8, VT_OVERLAY + HYPER_FT, BEAM_FT, DMA_QUEUE);
    }
    return TRUE;
}
