"""Full-colour pictures to Genesis tiles: the title, the portraits, the story's pictures.

    pic = convert(rgb, free=3, fixed=[genpal.FIRE])

A picture is cut into 8 x 8 tiles; each tile takes one palette of 15 colours
(entry 0 is never drawn, so a picture is opaque). The free palettes are
chosen here: the tiles are grouped by colour, each group's palette is its
15 commonest colours (k-means in CIELAB, snapped to the Genesis's 512 by
genpal.q), each tile goes to the palette that draws it best, and that is
repeated. Fixed palettes (the game's PAL0, which the text needs) are offered
to every tile too. Then the picture is drawn in its tiles' palettes, with
Floyd-Steinberg dithering where `dither` > 0 (per pixel, so a mask can keep
a logo crisp), and the tiles are deduplicated, flips included. `smooth`
keeps neighbouring tiles on one palette where that costs little, against
blocks in gradients.
"""

from dataclasses import dataclass

import numpy as np

import genpal

LEVELS = np.array([round(v * 255 / 7) for v in range(8)], dtype=float)


def srgb_to_lab(rgb):
    """(..., 3) 0-255 sRGB to CIELAB (D65)."""
    c = np.asarray(rgb, dtype=float) / 255
    lin = np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)
    m = np.array([[0.4124, 0.3576, 0.1805], [0.2126, 0.7152, 0.0722], [0.0193, 0.1192, 0.9505]])
    xyz = lin @ m.T / np.array([0.9505, 1.0, 1.089])
    f = np.where(xyz > 0.008856, np.cbrt(xyz), 7.787 * xyz + 16 / 116)
    return np.stack([116 * f[..., 1] - 16, 500 * (f[..., 0] - f[..., 1]), 200 * (f[..., 1] - f[..., 2])], -1)


def shown(levels):
    """Genesis levels (0-7 a channel) to 0-255."""
    return LEVELS[np.asarray(levels)]


@dataclass
class Picture:
    w: int                 # in tiles
    h: int
    pals: list             # each 16 Genesis colours as level tuples (entry 0 None); fixed ones first
    n_fixed: int
    tiles: list            # unique tiles, each 8 x 8 entries 0-15
    cells: np.ndarray      # (h, w) VDP map words without the base: palette, flips, tile index
    rgb: np.ndarray        # what it looks like on a Genesis, for previews

    def words(self, pal_base=0):
        """The map words, palette numbers offset by pal_base (a fixed palette
        is PAL0 when pal_base is 0; free ones follow)."""
        w = self.cells.copy()
        return (w + (pal_base << 13)).astype(np.uint16)


def _kmeans_palette(lab, weight, k, iters=12, seed=0):
    """Up to k Genesis colours (level tuples) for these pixels."""
    rng = np.random.default_rng(seed)
    if len(lab) == 0:
        return []
    # k-means++ seeding, weighted.
    cent = [lab[rng.choice(len(lab), p=weight / weight.sum())]]
    for _ in range(1, k):
        d = np.min(((lab[:, None, :] - np.array(cent)[None]) ** 2).sum(-1), axis=1) * weight
        if d.sum() <= 0:
            break
        cent.append(lab[rng.choice(len(lab), p=d / d.sum())])
    cent = np.array(cent)
    for _ in range(iters):
        lab_d = ((lab[:, None, :] - cent[None]) ** 2).sum(-1)
        a = lab_d.argmin(1)
        new = []
        for j in range(len(cent)):
            m = a == j
            if m.any():
                new.append((lab[m] * weight[m, None]).sum(0) / weight[m].sum())
        cent = np.array(new)
    return cent


def _lab_to_levels(cent_lab, lab_lut):
    """Snap CIELAB centroids to the nearest Genesis colours, distinct."""
    out = []
    for c in cent_lab:
        d = ((lab_lut - c) ** 2).sum(-1)
        for idx in np.argsort(d):
            lv = (idx >> 6, (idx >> 3) & 7, idx & 7)
            if lv not in out:
                out.append(lv)
                break
    return out


_ALL = np.array([(r, g, b) for r in range(8) for g in range(8) for b in range(8)])
_ALL_LAB = srgb_to_lab(shown(_ALL))


def _pal_lab(pal):
    return srgb_to_lab(shown([c for c in pal[1:] if c is not None]))


def _tile_errors(tlab, pals_lab, weight):
    """(tiles, palettes): how far each tile's pixels are from a palette, summed
    (weight 0 leaves a pixel out)."""
    out = np.zeros((len(tlab), len(pals_lab)))
    for p, pl in enumerate(pals_lab):
        d = ((tlab[:, :, None, :] - pl[None, None]) ** 2).sum(-1).min(-1)
        out[:, p] = (d * weight).sum(1)
    return out


def _smooth(err, th, tw, strength, passes=4):
    """Each tile's palette, the best for it but for a cost on differing
    from its neighbours': in a smooth gradient two palettes side by side
    draw the same colour differently, and show as blocks. strength is in
    units of a typical tile's error. Updated as a checkerboard, so it
    settles (iterated conditional modes)."""
    a = err.argmin(1).reshape(th, tw)
    if strength <= 0:
        return a.ravel()
    lam = strength * (np.median(err.min(1)) + 1.0)
    e = err.reshape(th, tw, -1)
    P = e.shape[2]
    parity = (np.add.outer(np.arange(th), np.arange(tw)) & 1).astype(bool)
    for _ in range(passes):
        for half in (False, True):
            pad = np.pad(a, 1, constant_values=-1)
            nb = np.stack([pad[:-2, 1:-1], pad[2:, 1:-1], pad[1:-1, :-2], pad[1:-1, 2:]])
            cost = e + lam * np.stack([((nb >= 0) & (nb != p)).sum(0) for p in range(P)], -1)
            best = cost.argmin(-1)
            a = np.where(parity == half, best, a)
    return a.ravel()


def convert(rgb, free=3, fixed=(), dither=0.8, iters=5, seed=0, colours=15, smooth=0.0, reserve=None,
            reserved=()):
    """rgb: (H, W, 3) uint8, H and W multiples of 8. fixed: palettes as
    genpal gives them (16 entries, 8-bit colours, entry 0 None). dither: a
    number, or an (H, W) array of strengths.

    reserve: an (H, W) array, 0 for most pixels, g for those that colour
    animation g (1 on) changes; reserved: each animation's colour (Genesis
    levels). Animation g's entry is 15 - len(reserved) + g in every free
    palette, so it changes whichever palette a tile has; tiles with such
    pixels keep off the fixed palettes, and the other colours are fewer.
    Returns a Picture."""
    rgb = np.asarray(rgb, dtype=float)[..., :3]
    H, W = rgb.shape[:2]
    assert H % 8 == 0 and W % 8 == 0, (H, W)
    th, tw = H // 8, W // 8
    lab = srgb_to_lab(rgb)
    tiled = lambda a: a.reshape(th, 8, tw, 8, *a.shape[2:]).swapaxes(1, 2).reshape(th * tw, 64, *a.shape[2:])  # noqa: E731
    tlab = tiled(lab)
    R = len(reserved)
    res = np.zeros((H, W), dtype=int) if reserve is None else np.asarray(reserve, dtype=int)
    tres = tiled(res)
    keep = (tres == 0).astype(float)
    colours = min(colours, 15 - R)
    fixed_lv = [[None] + [genpal.q(c) if c is not None else None for c in pal[1:]] for pal in fixed]

    # First grouping: k-means on each tile's mean and spread of colour.
    feat = np.concatenate([tlab.mean(1), tlab.std(1) * 0.5], 1)
    rng = np.random.default_rng(seed)
    cent = feat[rng.choice(len(feat), free, replace=False)]
    for _ in range(10):
        a = ((feat[:, None] - cent[None]) ** 2).sum(-1).argmin(1)
        cent = np.array([feat[a == j].mean(0) if (a == j).any() else cent[j] for j in range(free)])
    group = a

    pals = []
    for it in range(iters):
        pals = []
        for j in range(free):
            sel = group == j + len(fixed) if it else group == j
            px = tlab[sel][tres[sel] == 0]
            if len(px) == 0:
                px = tlab[tres == 0]
            # Quantize to a coarse grid with counts first: k-means on weights is quicker.
            key = np.round(px / 2).astype(int)
            uniq, inv, cnt = np.unique(key, axis=0, return_inverse=True, return_counts=True)
            mean = np.zeros((len(uniq), 3))
            np.add.at(mean, inv.ravel(), px)
            mean /= cnt[:, None]
            cent_lab = _kmeans_palette(mean, cnt.astype(float), colours, seed=seed + j)
            lv = _lab_to_levels(cent_lab, _ALL_LAB)
            pals.append([None] + lv + [None] * (15 - R - len(lv)) + [tuple(c) for c in reserved])
        allp = fixed_lv + pals
        err = _tile_errors(tlab, [_pal_lab(p if k < len(fixed) else p[:16 - R]) for k, p in enumerate(allp)], keep)
        err[(tres > 0).any(1), :len(fixed)] = np.inf  # animated pixels: only in a free palette
        group = _smooth(err, th, tw, smooth)

    allp = fixed_lv + pals
    pal_rgb = [np.array([shown(c) if c is not None else (1e6, 1e6, 1e6) for c in p], dtype=float) for p in allp]
    pal_lab = [srgb_to_lab(np.clip(pr, 0, 255)) for pr in pal_rgb]
    for k, (pl, p) in enumerate(zip(pal_lab, allp)):
        for i, c in enumerate(p):
            if c is None or i == 0 or (k >= len(fixed) and i > 15 - R):
                pl[i] = 1e6  # never chosen: the animations' are given
    cellpal = group.reshape(th, tw)

    # Draw: Floyd-Steinberg in each pixel's tile palette, in RGB, nearest in CIELAB.
    dmap = np.broadcast_to(np.asarray(dither, dtype=float), (H, W))
    work = rgb.copy()
    idx = np.zeros((H, W), dtype=np.uint8)
    out = np.zeros((H, W, 3))
    for y in range(H):
        xs = range(W) if y % 2 == 0 else range(W - 1, -1, -1)
        step = 1 if y % 2 == 0 else -1
        for x in xs:
            p = cellpal[y >> 3, x >> 3]
            if res[y, x]:
                i = 15 - R + res[y, x]
                idx[y, x] = i
                out[y, x] = pal_rgb[p][i]
                continue
            c = np.clip(work[y, x], 0, 255)
            cl = srgb_to_lab(c)
            i = int(((pal_lab[p] - cl) ** 2).sum(-1).argmin())
            idx[y, x] = i
            got = pal_rgb[p][i]
            out[y, x] = got
            s = dmap[y, x]
            if s <= 0:
                continue
            e = (c - got) * s
            nx = x + step
            if 0 <= nx < W:
                work[y, nx] += e * 7 / 16
            if y + 1 < H:
                if 0 <= x - step < W:
                    work[y + 1, x - step] += e * 3 / 16
                work[y + 1, x] += e * 5 / 16
                if 0 <= nx < W:
                    work[y + 1, nx] += e * 1 / 16

    # Tiles, deduplicated with flips.
    seen = {}
    tiles = []
    cells = np.zeros((th, tw), dtype=np.int64)
    for ty in range(th):
        for tx in range(tw):
            t = idx[ty * 8:ty * 8 + 8, tx * 8:tx * 8 + 8]
            word = None
            for hf, vf in ((0, 0), (1, 0), (0, 1), (1, 1)):
                v = t[:, ::-1] if hf else t
                v = v[::-1] if vf else v
                k = v.tobytes()
                if k in seen:
                    word = seen[k] | (hf << 11) | (vf << 12)
                    break
            if word is None:
                word = len(tiles)
                seen[t.tobytes()] = word
                tiles.append(t.copy())
            cells[ty, tx] = word | (int(cellpal[ty, tx]) << 13)
    return Picture(tw, th, allp, len(fixed), tiles, cells, out.astype(np.uint8))


def tile_words(tile):
    """An 8 x 8 tile as 8 u32 rows, 4 bits a pixel."""
    out = []
    for row in tile:
        v = 0
        for p in row:
            v = (v << 4) | int(p)
        out.append(v)
    return out
