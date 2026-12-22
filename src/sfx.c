#include "sfx.h"
#include "game.h"
#include "resources.h"
#include "gen/sfx_hold.h"

/*
 * MGF played each effect as an OPL2 register stream on its own two
 * channels (7 for the player, 8 for enemies). XGM2 plays samples, so
 * gtools/generate_sfx.py renders those streams to PCM, and the two
 * channels are XGM2's PCM channels 2 and 3 (1 is the music's). XGM2 mixes
 * them on FM6, which the music leaves free.
 *
 * MGF's rule holds: a lower priority never cuts off a higher one until its
 * stream has ended (sfx_hold, in frames); the release that rings on after
 * that gives way to anything. The samples include the release, so XGM2's own
 * priorities would hold the channel through it (nearly a second without
 * gunfire after a chain): all are given the same one. And one start per channel a frame, as MGF's "triggered":
 * a second of the same priority in that frame changes nothing.
 */

typedef struct
{
    const u8 *data;
    u16 len;
} sample_t;

#define S(name) {name, sizeof(name)}
static const sample_t samples[SFX_COUNT] = {
    [SFX_VULCAN] = S(sfx_vulcan),
    [SFX_HOMING] = S(sfx_homing),
    [SFX_SPREAD] = S(sfx_spread),
    [SFX_PLASMA] = S(sfx_plasma),
    [SFX_SWORD] = S(sfx_sword),
    [SFX_HYPER] = S(sfx_hyper),
    [SFX_PLAYER_DIE] = S(sfx_player_die),
    [SFX_CHAIN] = S(sfx_chain),
    [SFX_ABSORB] = S(sfx_absorb),
    [SFX_CLEAR] = S(sfx_clear),
    [SFX_LOCK] = S(sfx_lock),
    [SFX_EXTEND] = S(sfx_extend),
    [SFX_LEVELUP] = S(sfx_levelup),
    [SFX_ENEMY_FIRE] = S(sfx_enemy_fire),
    [SFX_EXPLODE] = S(sfx_explode),
    [SFX_BIG_EXPLODE] = S(sfx_big_explode),
    [SFX_WARNING] = S(sfx_warning),
    [SFX_BOSS_HIT] = S(sfx_boss_hit),
    [SFX_HISS] = S(sfx_hiss),
    [SFX_BLIP] = S(sfx_blip),
};

typedef struct
{
    SoundPCMChannel ch;
    u16 frame;   /* frame_count of the last start */
    u8 priority; /* of the last start */
    u8 hold;     /* frames it keeps that priority */
} channel_t;

/* Below the music's PCM (7 or 15), the same for every effect: see above. */
#define XGM2_PRIORITY 6

static channel_t ch_player = {.ch = SOUND_PCM_CH2};
static channel_t ch_enemy = {.ch = SOUND_PCM_CH3};

void sfx_init(void)
{
    ch_player.frame = ch_enemy.frame = 0xFFFF;
}

static void play(channel_t *c, u8 id, u8 priority)
{
    u16 age = frame_count - c->frame;
    if (age < c->hold && priority < c->priority)
        return;
    if (age == 0 && priority <= c->priority)
        return;
    const sample_t *s = &samples[id];
    if (XGM2_playPCMEx(s->data, s->len, c->ch, XGM2_PRIORITY, FALSE, FALSE)) {
        c->frame = frame_count;
        c->priority = priority;
        c->hold = sfx_hold[id];
    }
}

void sfx_player(u8 id, u8 priority)
{
    play(&ch_player, id, priority);
}

void sfx_enemy(u8 id, u8 priority)
{
    play(&ch_enemy, id, priority);
}
