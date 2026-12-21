#ifndef OVERLAY_H
#define OVERLAY_H
#include <genesis.h>

/*
 * VT_OVERLAY: VRAM for art too big to keep resident and never needed at
 * once. MGF drew these doubled (MODE5_HDOUBLE | VDOUBLE), which the VDP
 * can't, so the art is stored doubled and copied in when shown:
 *
 *   OV_HYPER   the hyper sword's frame (96x64) and its beam's (32x128)
 *   OV_BANNER  "STAGE n" or "WARNING", 128-192 x 32
 *   OV_TEXT    six more playfield text rows (the title)
 *
 * The hyper sword wins: a banner still up when it fires goes away.
 */
enum
{
    OV_FREE,
    OV_TEXT,
    OV_BANNER,
    OV_HYPER,
};

extern u8 ov_owner;
bool ov_claim(u8 who);
void ov_release(u8 who);

/* Banners (MGF stage.c banner(), warning_banner()). */
void ov_banner_stage(u8 stage_num);
void ov_banner_warning(bool red);
void ov_banner_hide(void);
void ov_banner_draw(void);

/* TRUE if the hyper sword loads nothing this frame (it loads up to 5 KB, most
 * of a vblank, every fourth frame): room for someone else's art. */
bool ov_quiet(void);
/* The hyper sword's frame (0-3) and its beam's (0-1), loaded if they changed.
 * Returns the first tile of each in *sword and *beam. */
bool ov_hyper(u8 sword_frame, u8 beam_frame, u16 *sword, u16 *beam);

#endif
