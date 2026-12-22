#include "music.h"

extern const u8 drv_xgm2[0x2000]; /* SGDK's driver, as it is loaded; the header isn't installed */

static const u8 *playing;

/*
 * XGM2 silences the YM2612 when a track starts, stops or pauses (its FM_mute),
 * but a held note could ring on into the next track, mostly the lead's: it
 * writes the key offs 56 Z80 cycles apart, and the chip takes a key change only
 * as its scan reaches that channel, once in 67. A key off that the next one
 * overtakes is lost, one time in 6 on the real chip (MAME takes each at once).
 * So its waits are made longer in the driver's copy in the Z80's RAM: they call
 * the driver's own 73-cycle wait, not its 46.
 */
volatile u8 music_mute_fixed; /* waits lengthened: 4; for test scripts */

static void fix_mute(void)
{
    const u8 *d = drv_xgm2;
    u16 mute = 0, wait73 = 0;
    /* ld (hl),0 / call wait46 / ld (hl),1 / call wait46 / ld (hl),2 */
    for (u16 i = 0; i < sizeof(drv_xgm2) - 48; i++) {
        if (d[i] == 0x36 && d[i + 1] == 0 && d[i + 2] == 0xCD && d[i + 5] == 0x36 && d[i + 6] == 1 &&
            d[i + 7] == 0xCD && d[i + 10] == 0x36 && d[i + 11] == 2) {
            mute = i;
            break;
        }
    }
    if (!mute)
        return;
    u8 lo = d[mute + 3], hi = d[mute + 4];
    /* wait73: call wait46 / ret */
    for (u16 i = 0; i < sizeof(drv_xgm2) - 4; i++) {
        if (d[i] == 0xCD && d[i + 1] == lo && d[i + 2] == hi && d[i + 3] == 0xC9) {
            wait73 = i;
            break;
        }
    }
    if (!wait73)
        return;
    vu8 *z = (vu8 *)Z80_RAM;
    bool taken = Z80_getAndRequestBus(TRUE);
    for (u16 i = mute; i < mute + 40; i++) {
        if (d[i] == 0xCD && d[i + 1] == lo && d[i + 2] == hi && z[i] == 0xCD && z[i + 1] == lo && z[i + 2] == hi) {
            z[i + 1] = (u8)wait73;
            z[i + 2] = (u8)(wait73 >> 8);
            music_mute_fixed++;
        }
    }
    if (!taken)
        Z80_releaseBus();
}

void music_init(void)
{
    playing = NULL;
    Z80_loadDriver(Z80_DRIVER_XGM2, TRUE);
    fix_mute();
}

void music_play(const u8 *track)
{
    if (track == playing && XGM2_isPlaying())
        return;
    playing = track;
    XGM2_setLoopNumber(-1);
    XGM2_play(track);
}

void music_play_once(const u8 *track)
{
    playing = track;
    XGM2_setLoopNumber(0);
    XGM2_play(track);
}

void music_stop(void)
{
    playing = NULL;
    XGM2_stop();
}

void music_pause(bool on)
{
    if (!playing)
        return;
    if (on)
        XGM2_pause();
    else
        XGM2_resume();
}
