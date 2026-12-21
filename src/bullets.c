#include "bullets.h"
#include "bg.h"
#include "fx.h"
#include "game.h"
#include "player.h"
#include "sprites.h"
#include "util.h"
#include "vram.h"

#define BL_N 64 /* MGF's SPR_BULLET_N; a power of two */

/* MGF kept an array per field, which suits the 6502; the 68000 walks one
 * array of structs through a pointer much faster. */
typedef struct
{
    u16 x, y; /* bullet space, 8.8 fixed point; see game.h */
    s16 vx, vy;
    /* The sprite's tile, frame included (MGF's bframe; here set at launch and
     * on the animation frames rather than looked up for every bullet drawn). */
    u16 attr;
    u8 kind;
} bullet_t;
static bullet_t bl[BL_N];
static u8 next_free;
u8 bullet_count;

/*
 * NORMAL and TEDDY BEAR have about half the bullets, AtariGammaForce's way
 * (its objects.asm): single shots go half the time, fans and rings have half
 * as many over the same spread, and fewer fly at once.
 */
#define BL_EASY 40 /* the 7800's 10 of 16 */
static inline u8 bullet_room(void)
{
    u8 cap = difficulty == DIFF_EXPERT ? BL_N : BL_EASY;
    return bullet_count < cap ? (u8)(cap - bullet_count) : 0;
}

/* Whether a single shot goes. The 7800's went by turns; here by this row of
 * bits, half of them set, one of each pair, but in no steady rhythm: of two
 * guns that fire together, turns would silence the same one for good. */
static bool single_goes(void)
{
    static u16 row = 0x6996;
    if (difficulty == DIFF_EXPERT)
        return TRUE;
    row = (u16)((row << 1) | (row >> 15));
    return row & 1;
}

/* A fan or ring of n thinned. An odd fan stays odd, so that its middle
 * bullet, often the aimed one, stays. */
static bool thin(u8 *n, u8 *step)
{
    if (difficulty == DIFF_EXPERT)
        return TRUE;
    if (*n == 1)
        return single_goes();
    u8 half = (u8)((*n + 1) >> 1);
    if ((*n & 1) && !(half & 1))
        half--;
    *n = half;
    *step <<= 1;
    return TRUE;
}

/* Each kind's first tile (MGF's kind_img): pink and blue are copies of the
 * same art in PAL0, where MGF switched palettes. */
static const u16 kind_vt[] = {
    0,
    VT_BULLET8_PINK + 0 * BULLET8_PINK_FT, /* ORB */
    VT_BULLET8_BLUE + 0 * BULLET8_BLUE_FT,
    VT_BULLET16_PINK,
    VT_BULLET16_BLUE,
    VT_BULLET8_PINK + 2 * BULLET8_PINK_FT, /* NEEDLE */
};

void bullets_reset(void)
{
    for (u8 i = 0; i < BL_N; i++)
        bl[i].kind = BK_NONE;
    bullet_count = 0;
    next_free = 0;
}

void bullet_fire(s16 gx, s16 gy, u8 angle, u8 speed, u8 kind)
{
    s16 x = gx + BS_X, y = gy + BS_Y;
    if (x < 0 || x > 255 || y < 0 || y > 255)
        return;
    /* Full: a ring fired into a full screen must not search it 16 times. */
    if (!bullet_room() || !single_goes())
        return;
    u8 i = next_free;
    while (bl[i].kind != BK_NONE)
        i = (u8)((i + 1) & (BL_N - 1));
    next_free = (u8)((i + 1) & (BL_N - 1));
    bullet_count++;
    bullet_t *b = &bl[i];
    b->kind = kind;
    b->attr = kind_vt[kind];
    b->x = (u16)x << 8;
    b->y = (u16)y << 8;
    b->vx = vel88(COS8(angle), speed);
    b->vy = vel88(SIN8(angle), speed);
}

static void launch(s16 gx, s16 gy, u8 angle, u8 speed, u8 kind, u8 kind2, u8 n, u8 step)
{
    s16 x = gx + BS_X, y = gy + BS_Y;
    if (x < 0 || x > 255 || y < 0 || y > 255)
        return;
    u8 room = bullet_room();
    if (n > room)
        n = room;
    if (!n)
        return;
    bullet_count += n;
    bullet_t *b = &bl[next_free];
    for (; n; n--) {
        while (b->kind != BK_NONE)
            if (++b == bl + BL_N)
                b = bl;
        b->kind = kind;
        b->attr = kind_vt[kind];
        b->x = (u16)x << 8;
        b->y = (u16)y << 8;
        b->vx = vel88(COS8(angle), speed);
        b->vy = vel88(SIN8(angle), speed);
        angle += step;
        u8 k = kind;
        kind = kind2;
        kind2 = k;
    }
    /* The next search starts at the last one launched: it moves on by itself. */
    next_free = (u8)(b - bl);
}

void bullet_volley(s16 gx, s16 gy, u8 angle, u8 speed, u8 kind, u8 kind2, u8 n, u8 step)
{
    if (thin(&n, &step))
        launch(gx, gy, angle, speed, kind, kind2, n, step);
}

void bullet_fan(s16 gx, s16 gy, u8 angle, u8 speed, u8 kind, u8 n, u8 step)
{
    if (thin(&n, &step))
        launch(gx, gy, (u8)(angle - (u8)((n - 1) * step / 2)), speed, kind, kind, n, step);
}

static void kill(bullet_t *b)
{
    b->kind = BK_NONE;
    bullet_count--;
}

#define BIG(k) ((k) == BK_PINK_BIG || (k) == BK_BLUE_BIG)

void bullets_update(void)
{
    u8 px = pl_bx, py = pl_by;
    bool vulnerable = player_vulnerable();
    bool anim = (frame_count & 7) == 0;
    u8 anim_frame = (u8)((frame_count >> 3) & 1);
    VDPSprite *e = spr_open(SG_BULLET), *end = spr_room_end(SG_BULLET);

    bool hazard = bg_hazard, sword = sword_active, hyper = hyper_timer != 0;
    u8 turn = (u8)frame_count;

    /* Until every live bullet has been seen. */
    u8 left = bullet_count;
    for (bullet_t *b = bl; left; b++) {
        turn++;
        u8 k = b->kind;
        if (k == BK_NONE)
            continue;
        left--;
        b->x += (u16)b->vx;
        b->y += (u16)b->vy;
        u8 x = (u8)(b->x >> 8);
        u8 y = (u8)(b->y >> 8);
        if (x < 20 || x > 236 || y < 2 || y > 250) {
            kill(b);
            continue;
        }
        /* A tower stops a bullet; a quarter of them are checked each frame (MGF:
         * half). The fastest moves 10 pixels in four, and a tower's tile is 16. */
        if (hazard && !(turn & 3) && bg_sky_hit_bs(x, y)) {
            kill(b);
            continue;
        }
        bool big = BIG(k);
        u8 r = big ? 5 : 3;
        if (sword && (BK_IS_PINK(k) || hyper) && x >= sword_x0 && x < sword_x1 && y >= sword_y0 &&
            y < sword_y1) {
            sword_absorb();
            fx_spark(x, y);
            kill(b);
            continue;
        }
        if (vulnerable && absdiff8(x, px) < r && absdiff8(y, py) < r) {
            kill(b);
            player_hit();
            vulnerable = FALSE;
            continue;
        }
        if (anim && k != BK_NEEDLE)
            b->attr = (u16)(kind_vt[k] + (big ? anim_frame * BULLET16_PINK_FT : anim_frame));
        if (e == end) {
            spr_dropped++;
            continue;
        }
        /* Bullet space to screen: x - BS_X + PF_X - half width, and the
         * VDP's 128 on each axis. */
        if (big) {
            e->y = (s16)((s16)y + (128 - BS_Y - 8));
            e->size = SPRITE_SIZE(2, 2);
            e->x = (s16)((s16)x + (128 + PF_X - BS_X - 8));
        } else {
            e->y = (s16)((s16)y + (128 - BS_Y - 4));
            e->size = SPRITE_SIZE(1, 1);
            e->x = (s16)((s16)x + (128 + PF_X - BS_X - 4));
        }
        e->attribut = b->attr;
        e++;
    }
    spr_close(SG_BULLET, e);
}

u8 bullets_cancel_all(void)
{
    u8 n = 0;
    for (bullet_t *b = bl; b < bl + BL_N; b++) {
        if (b->kind != BK_NONE) {
            if ((n & 3) == 0)
                fx_spark((u8)(b->x >> 8), (u8)(b->y >> 8));
            kill(b);
            n++;
        }
    }
    return n;
}
