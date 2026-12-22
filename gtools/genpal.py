"""The Genesis palettes, and how MegaGammaForce's palettes map onto them.

The Genesis has four palettes of 15 colours (entry 0 is transparent),
3 bits a channel. MegaGammaForce has eleven resident palettes and five a
stage, so the two shared ones are designed here by hand and every MGF
palette entry is mapped to the nearest colour among those it may use.

    PAL0 FIRE   player, shots, bullets, explosions, HUD text and panels
    PAL1 ENEMY  enemies: shared metal and glow, and one 3-shade ramp per
                chain colour (red, blue, yellow); gray enemies use metal.
                Each chain colour is its own copy of the art.
    PAL2 GROUND the stage's ground (MGF TILES, as it is)
    PAL3 SKY    the stage's sky layer; during the boss, the boss and its hull
"""

import sys
from pathlib import Path

MGF = Path(__file__).resolve().parents[3] / "rp6502" / "MegaGammaForce"
sys.path.insert(0, str(MGF / "gtools" / "art"))
import palettes as P  # noqa: E402  (MegaGammaForce's palettes)

T = None


def L(r, g, b):
    """A colour given in Genesis levels, 0-7 a channel."""
    return (round(r * 255 / 7), round(g * 255 / 7), round(b * 255 / 7))


FIRE = [
    T,
    L(0, 0, 1),  # 1 outline, HUD panel
    L(1, 2, 3),  # 2 silver ramp (blue-gray), HUD border
    L(3, 3, 4),  # 3
    L(4, 5, 6),  # 4
    L(6, 6, 7),  # 5
    L(1, 3, 6),  # 6 blue: player accent, blue bullets
    L(3, 6, 7),  # 7 light blue: canopy, cyan shots, blue bullets' glow
    L(7, 7, 7),  # 8 white
    L(6, 1, 4),  # 9 pink bullets
    L(7, 4, 6),  # 10 pink light
    L(7, 4, 1),  # 11 orange: engine, explosions, spread
    L(7, 6, 2),  # 12 yellow
    L(6, 1, 1),  # 13 red: trim, explosions
    L(1, 6, 3),  # 14 green shots
    L(4, 2, 7),  # 15 violet
]

ENEMY = [
    T,
    L(1, 0, 1),  # 1 outline
    L(1, 1, 2),  # 2 metal (and gray enemies' armour)
    L(3, 3, 4),  # 3
    L(5, 5, 6),  # 4
    L(3, 0, 1),  # 5 red ramp
    L(6, 1, 1),  # 6
    L(7, 4, 3),  # 7
    L(0, 1, 4),  # 8 blue ramp
    L(2, 4, 7),  # 9
    L(5, 6, 7),  # 10
    L(4, 3, 0),  # 11 yellow ramp
    L(7, 6, 1),  # 12
    L(7, 7, 4),  # 13
    L(2, 7, 4),  # 14 green glow
    L(7, 7, 7),  # 15 white
]

_SHARED_ENEMY = [1, 2, 3, 4, 14, 15]
ENEMY_ALLOWED = {
    "RED": _SHARED_ENEMY + [5, 6, 7],
    "BLUE": _SHARED_ENEMY + [8, 9, 10],
    "YELLOW": _SHARED_ENEMY + [11, 12, 13],
    "GRAY": _SHARED_ENEMY,
}

# Which Genesis palette each MGF resident palette's art is drawn into.
RESIDENT = {
    "PLAYER": "FIRE",
    "SHOTS": "FIRE",
    "BULLET_PINK": "FIRE",
    "BULLET_BLUE": "FIRE",
    "EXPLOSION": "FIRE",
    "HUD": "FIRE",
}

PAL_INDEX = {"FIRE": 0, "ENEMY": 1, "GROUND": 2, "SKY": 3}


def level(v):
    """An 8-bit channel to the Genesis's 3 bits."""
    return min(7, (v * 7 + 127) // 255)


def _lab(c):
    """An 8-bit sRGB colour in CIELAB (D65)."""
    lin = [(v / 255 / 12.92) if v <= 10 else ((v / 255 + 0.055) / 1.055) ** 2.4 for v in c]
    x = (0.4124 * lin[0] + 0.3576 * lin[1] + 0.1805 * lin[2]) / 0.9505
    y = 0.2126 * lin[0] + 0.7152 * lin[1] + 0.0722 * lin[2]
    z = (0.0193 * lin[0] + 0.1192 * lin[1] + 0.9505 * lin[2]) / 1.089
    f = [t ** (1 / 3) if t > 0.008856 else 7.787 * t + 16 / 116 for t in (x, y, z)]
    return (116 * f[1] - 16, 500 * (f[0] - f[1]), 200 * (f[1] - f[2]))


_Q = {}


def q(c):
    """A colour in Genesis levels, 0-7 a channel.

    Rounding each channel on its own turns MGF's blue-grays and navies teal
    (122,130,150 became 3,4,4): with 3 bits, green often rounds up where blue
    rounds down. So of the 8 levels around the colour, take the nearest in
    CIELAB, a shift in hue costing twice what one in lightness does."""
    if c is None:
        return None
    c = tuple(c)
    if c not in _Q:
        lo = [min(6, v * 7 // 255) for v in c]
        la, aa, ba = _lab(c)

        def cost(g):
            lb, ab, bb = _lab([round(v * 255 / 7) for v in g])
            return (la - lb) ** 2 + (aa - ab) ** 2 + (ba - bb) ** 2

        _Q[c] = min(((lo[0] + i, lo[1] + j, lo[2] + k) for i in (0, 1) for j in (0, 1) for k in (0, 1)), key=cost)
    return _Q[c]


def shown(c):
    """What a Genesis colour looks like, 8 bits a channel (linear levels)."""
    return None if c is None else tuple(round(v * 255 / 7) for v in q(c))


def vdp(c):
    """A colour as a VDP CRAM word: 0000 BBB0 GGG0 RRR0."""
    if c is None:
        return 0
    r, g, b = q(c)
    return (b << 9) | (g << 5) | (r << 1)


def dist(a, b):
    """Redmean colour distance, on 8-bit colours."""
    rm = (a[0] + b[0]) / 2
    dr, dg, db = a[0] - b[0], a[1] - b[1], a[2] - b[2]
    return (2 + rm / 256) * dr * dr + 4 * dg * dg + (2 + (255 - rm) / 256) * db * db


def nearest(c, pal, allowed=None):
    """Index in pal (never 0) closest to colour c, among allowed indices."""
    idx = allowed or [i for i in range(1, len(pal)) if pal[i] is not None]
    return min(idx, key=lambda i: dist(c, shown(pal[i])))


def remap(src, pal, allowed=None, keep_zero=True):
    """A 16-entry index map from MGF palette src into Genesis palette pal.
    Entry 0 stays transparent unless keep_zero is False."""
    m = []
    for i, c in enumerate(src):
        if c is None or (i == 0 and keep_zero):
            m.append(0)
        else:
            m.append(nearest(c, pal, allowed))
    return m


def stage_palette(src):
    """A stage's own palette (ground or sky), quantized as it is. Entry 0 is
    kept: the ground's is the backdrop colour."""
    return [shown(c) if c is not None else None for c in src]


# Boss colours chosen by hand, by stage: the nearest Genesis colour to a
# blue-gray is often teal, and to a pale brown green.
_STEEL = [L(1, 1, 2), L(2, 2, 3), L(3, 3, 4), L(4, 4, 5), L(5, 5, 6)]
_CHITIN = [L(1, 0, 1), L(2, 1, 3), L(3, 2, 4), L(4, 3, 5), L(5, 4, 6)]
_GOLD = [L(3, 2, 0), L(4, 3, 1), L(6, 4, 1), L(7, 6, 3), L(7, 7, 5)]
BOSS_FIX = {
    3: {
        # The deck's steel and the armour on it: one ramp.
        **dict(zip([(34, 38, 48), (56, 62, 76), (86, 94, 110), (126, 134, 150), (176, 184, 198)], _STEEL)),
        **dict(zip([(34, 40, 52), (58, 66, 82), (90, 100, 118), (134, 144, 162), (190, 198, 212)], _STEEL)),
        (36, 40, 52): _STEEL[0],
        (14, 16, 22): L(0, 0, 0),   # shadow, as the outline
        (226, 176, 40): L(7, 6, 1), (255, 210, 60): L(7, 6, 1),                       # hazard stripes, lit windows
        (150, 36, 36): L(4, 1, 1), (110, 26, 26): L(4, 1, 1), (180, 50, 40): L(4, 1, 1),  # reds
        (200, 255, 240): L(7, 7, 7), (228, 234, 240): L(7, 7, 7), (255, 250, 220): L(7, 7, 7),
    },
    4: {(110, 84, 64): L(3, 2, 1), (156, 128, 98): L(5, 4, 3), (204, 180, 146): L(6, 5, 4), (240, 226, 196): L(7, 6, 5)},  # the wyrm's shell
    6: {
        # The station's steel, the ring's and the parts' alike.
        **dict(zip([(46, 50, 64), (78, 84, 102), (120, 128, 148), (170, 178, 196), (226, 230, 240)],
                   [L(1, 1, 2), L(2, 2, 3), L(3, 3, 4), L(5, 5, 6), L(6, 6, 7)])),
        (36, 40, 60): L(1, 1, 2), (14, 16, 26): L(0, 0, 0),  # vents, shadow
    },
    7: {
        # The gun platform's gunmetal, plain grays, and one copper ramp with the hazard stripes.
        **dict(zip([(44, 46, 50), (72, 74, 78), (108, 108, 110), (150, 148, 146), (204, 200, 194)],
                   [L(1, 1, 1), L(2, 2, 2), L(3, 3, 3), L(4, 4, 4), L(6, 6, 6)])),
        (226, 222, 214): L(6, 6, 6), (40, 36, 46): L(1, 1, 1), (14, 14, 18): L(0, 0, 0), (8, 8, 14): L(0, 0, 0),
        (110, 50, 20): L(3, 1, 0), (190, 100, 40): L(5, 3, 1), (250, 170, 90): L(7, 5, 2),
        (230, 170, 30): L(7, 5, 2), (255, 200, 60): L(7, 5, 2),
        (240, 210, 255): L(7, 6, 7), (255, 250, 220): L(7, 6, 7), (130, 36, 40): L(4, 1, 1),
    },
    8: {
        # The hive's chitin, kept violet (the nearest colours are magenta), the hull's and the parts' alike.
        **dict(zip([(34, 18, 42), (58, 32, 70), (90, 54, 100), (130, 86, 136), (178, 134, 172)], _CHITIN)),
        **dict(zip([(40, 22, 50), (66, 38, 80), (100, 60, 112), (146, 96, 150), (196, 150, 190)], _CHITIN)),
        (44, 20, 40): _CHITIN[0], (14, 6, 18): L(0, 0, 0), (14, 6, 16): L(0, 0, 0), (8, 4, 12): L(0, 0, 0),
        (210, 140, 40): L(7, 5, 2), (255, 170, 60): L(7, 5, 2),                        # amber, iris
        (226, 214, 190): L(6, 6, 5), (240, 236, 220): L(6, 6, 5),                      # bone, the eye's white
        (170, 245, 130): L(5, 7, 4), (140, 255, 200): L(5, 7, 4),                      # the pods' glow
    },
    9: {
        # One ramp of gold for the hull and the parts, without the green the nearest browns have.
        **dict(zip([(90, 60, 20), (140, 100, 40), (196, 150, 60), (232, 198, 110), (255, 240, 190)], _GOLD)),
        **dict(zip([(120, 90, 40), (170, 130, 60), (214, 176, 96), (240, 214, 150), (255, 248, 220)],
                   [_GOLD[1], _GOLD[2], _GOLD[3], _GOLD[3], _GOLD[4]])),
        (20, 10, 0): L(1, 0, 0), (20, 8, 0): L(1, 0, 0), (30, 16, 4): L(1, 0, 0), (60, 36, 10): L(3, 2, 0),
        (150, 20, 40): L(4, 0, 1), (210, 40, 60): L(6, 1, 1), (180, 30, 40): L(4, 0, 1),
    },
}

# Water and ice, bluer than the nearest Genesis colour (stages, entries
# 1-12 of the ground and sky palettes). On a console and a TV the blues
# with green a step or two under them read green (MAME shows them blue):
# the DAC lifts the low levels more than the high, and a TV tints. So a
# blue gets a step more blue, and green `gap` under it (but not under red:
# the grays and lavenders stay). The sea's dark blues need 3; the ice's
# pale ones only 2, and a green a step over red, or they turn lavender.
COOL_STAGES = {1: (3, 0), 3: (3, 0), 5: (2, 1)}


def cool(c, gap, over_red):
    if c is None:
        return c
    r, g, b = q(c)
    if not (b > g >= r and b - r >= 2):
        return c
    b = min(7, b + 1)
    return L(r, min(g, max(r + (over_red if g > r else 0), b - gap)), b)


# Ground and sky colours chosen by hand, by stage and palette entry, where
# the nearest Genesis colour still reads wrong.
GROUND_FIX = {
    1: {
        # The sea: (0,1,2) is the nearest to MGF's navy, and on screen it is
        # teal (and (0,1,3) on a console still is). Bluer, its shimmer (2-4
        # rotate) kept a step apart.
        0: L(0, 0, 1), 1: L(0, 0, 4), 2: L(0, 0, 4), 3: L(0, 1, 5), 4: L(0, 2, 5),
        # The deck's lines and edges: grays, not the lavender of (4,4,5).
        6: L(1, 1, 2), 8: L(3, 3, 4), 10: L(0, 0, 1),
    },
}

# Stages whose boss's wrecks are drawn in its own palette, not PAL1, which
# has no browns.
WRECK_OWN = {4, 6, 7, 8, 9}


def merge_hull(hull, hull_use, boss, boss_use, fix):
    """A tile boss's two MGF palettes as one: its hull's (LAYER) and its
    parts' (BOSS) share PAL3. hull_use, boss_use: how much each entry is drawn.

    The entries bg.c animates stay where they are, for the hull alone: 2-4
    (they rotate) and the lamps, 13 and 14 (they blink), if the hull draws
    with them. The other colours are merged, the pair that costs least first,
    until they fit in what is left. Returns the palette, the hull's and the
    boss's index maps, and the animated entries as bg.h's HULL_ bits.
    fix: colours chosen by hand (BOSS_FIX)."""
    hull, boss = ([fix.get(c, c) for c in pal] for pal in (hull, boss))
    fixed = {}
    cycle = 0
    if any(hull_use[i] for i in (2, 3, 4)):
        fixed.update({i: shown(hull[i]) for i in (2, 3, 4)})
        cycle |= 1
    for i, bit in ((13, 2), (14, 4)):
        if hull_use[i]:
            fixed[i] = shown(hull[i])
            cycle |= bit
    pool = {}
    for pal, use, keep in ((hull, hull_use, fixed), (boss, boss_use, {})):
        total = sum(use[1:]) or 1
        for i in range(1, 16):
            if use[i] and i not in keep:
                c = shown(pal[i])
                pool[c] = pool.get(c, 0) + use[i] / total
    slots = [i for i in range(1, 16) if i not in fixed]
    while len(pool) > len(slots):
        # The square root keeps small bright details (a reactor's core).
        a, b = min(((a, b) for a in pool for b in pool if a != b and pool[a] <= pool[b]),
                   key=lambda ab: pool[ab[0]] ** 0.5 * dist(*ab))
        pool[b] += pool.pop(a)
    out = [None] * 16
    for i, c in zip(slots, sorted(pool, key=sum)):
        out[i] = c
    static = [i for i in slots if out[i] is not None]
    maps = [[0 if i == 0 or not use[i] else i if i in keep else nearest(pal[i], out, static) for i in range(16)]
            for pal, use, keep in ((hull, hull_use, fixed), (boss, boss_use, {}))]
    for i, c in fixed.items():
        out[i] = c
    return out, maps[0], maps[1], cycle


def report(name, src, pal, m):
    """Lines describing how far each used colour moved."""
    out = []
    for i, c in enumerate(src):
        if c is None or m[i] == 0:
            continue
        g = shown(pal[m[i]])
        d = dist(c, g) ** 0.5
        if d > 60:
            out.append(f"  {name}[{i}] {c} -> {m[i]} {g}  (moved {d:.0f})")
    return out


# The enemy bullets' colours, chosen by hand (MGF's 1-5: outline, body,
# light, glow, core). Nearest colours gave both kinds the same silver and
# white core, so pink and blue were hard to tell apart, worst on stage 9's
# sun: here each is solid in its own colour, light toward the core (blue
# more so, for stage 1 and 3's dark seas), with a dark outline round it.
BULLET_MAPS = {
    "BULLET_PINK": [0, 1, 9, 9, 10, 10] + [0] * 10,
    "BULLET_BLUE": [0, 1, 6, 7, 7, 7] + [0] * 10,
}


def resident_maps():
    """Index maps for every MGF resident palette, keyed by its name."""
    maps = {}
    for name, target in RESIDENT.items():
        maps[name] = BULLET_MAPS.get(name) or remap(getattr(P, name), FIRE)
    for col, allowed in ENEMY_ALLOWED.items():
        maps["ENEMY_" + col] = remap(getattr(P, "ENEMY_" + col), ENEMY, allowed)
    return maps
