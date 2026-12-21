#include "music.h"

static const u8 *playing;

void music_init(void)
{
    playing = NULL;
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
