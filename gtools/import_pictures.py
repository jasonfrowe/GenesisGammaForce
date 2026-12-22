#!/usr/bin/env python3
"""Full-colour pictures for the Genesis: story/art/ -> src/gen/pictures.c, .h.

    .venv/bin/python gtools/import_pictures.py [--preview out/preview]

AtariGammaForce's concept art (story/art/, copied from its storyboard/img/),
composed here and converted by genimage.py:

    title   the ship over the Earth, letterboxed (320 x 176) above the
            title's menu; its painted GAMMA FORCE replaced by a GENESIS
            GAMMA FORCE logo in MegaGammaForce's bevelled letters (logo.py).
            PAL0 (FIRE) is fixed, for the menu's text; PAL1-3 are its own.

src/picture.c shows them.
"""

import argparse
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

import genimage
import genpal
from import_mgf import CFile

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / "story" / "art"
sys.path.insert(0, str(genpal.MGF / "gtools" / "art"))
import logo  # noqa: E402  (MegaGammaForce's title logo)
import palettes as P  # noqa: E402
from kit import Sprite  # noqa: E402

logo.GLYPHS.update({
    "N": ["X...X", "XX..X", "X.X.X", "X..XX", "X...X", "X...X", "X...X"],
    "S": [".XXXX", "X....", "X....", ".XXX.", "....X", "....X", "XXXX."],
    "I": ["XXXXX", "..X..", "..X..", "..X..", "..X..", "..X..", "XXXXX"],
})


def grow(m, n=1):
    """A mask grown by n pixels, across and down."""
    for _ in range(n):
        g = m.copy()
        g[1:] |= m[:-1]
        g[:-1] |= m[1:]
        g[:, 1:] |= m[:, :-1]
        g[:, :-1] |= m[:, 1:]
        m = g
    return m


def genesis_logo():
    """GENESIS in chrome over GAMMA and FORCE in gold, as MGF's logo drew
    MEGA GAMMA over FORCE. Returns its colours and where it is drawn."""
    w, h = 150, 92
    s = Sprite(w, h)
    small, big = 2, 5
    logo._line(s, "GENESIS", (w - (7 * 6 * small - small)) // 2, 1, small, "chrome", 1.2)
    wb = 5 * 6 * big - big
    logo._line(s, "GAMMA", (w - wb) // 2, 18, big, "gold", 2.6)
    logo._line(s, "FORCE", (w - wb) // 2, 18 + 7 * big + 4, big, "gold", 2.6)
    idx = s.render(logo.MATS, gloss=0.6, ambient=0.25)
    pal = np.array([c or (0, 0, 0) for c in P.BOSS], dtype=float)
    return pal[idx], idx > 0


def title():
    """The title picture (320 x 224) and how much to dither each pixel."""
    src = Image.open(ART / "gamma_force_ship_concept.jpg").convert("RGB")
    # The painted logo and its caption: covered with the sky below them,
    # mirrored and blurred.
    box = (925, 25, 1345, 220)
    below = src.crop((box[0], box[3], box[2], 2 * box[3] - box[1])).transpose(Image.FLIP_TOP_BOTTOM)
    src.paste(below.filter(ImageFilter.GaussianBlur(14)), box[:2])
    pic = np.asarray(src.crop((0, 6, 1376, 763)).resize((320, 176), Image.LANCZOS), dtype=float).copy()
    rgb, mask = genesis_logo()
    h, w = mask.shape
    x0, y0 = 320 - w - 4, 2
    edge = grow(mask, 2) & ~mask
    sub = pic[y0:y0 + h, x0:x0 + w]
    sub[edge] = (4, 4, 16)
    sub[mask] = rgb[mask]
    full = np.zeros((224, 320, 3))
    full[:176] = pic
    dither = np.full((224, 320), 0.8)
    dither[y0:y0 + h, x0:x0 + w][mask | edge] = 0  # the logo stays crisp
    return full.astype(np.uint8), dither


def emit(f, name, pic, pal_base, doc):
    """A picture_t, its tiles, map and palettes."""
    words = [w for t in pic.tiles for w in genimage.tile_words(t)]
    f.c.append(f"static const u32 {name}_tiles[{len(words)}] = {{")
    for i in range(0, len(words), 8):
        f.c.append("    " + ", ".join(f"0x{w:08X}" for w in words[i:i + 8]) + ",")
    f.c += ["};", ""]
    cells = pic.words(pal_base).ravel()
    f.c.append(f"static const u16 {name}_map[{len(cells)}] = {{")
    for i in range(0, len(cells), 16):
        f.c.append("    " + ", ".join(f"0x{w:04X}" for w in cells[i:i + 16]) + ",")
    f.c += ["};", ""]
    free = pic.pals[pic.n_fixed:]
    pw = [0 if c is None else (c[2] << 9) | (c[1] << 5) | (c[0] << 1) for p in free for c in p]
    f.c.append(f"static const u16 {name}_pals[{len(pw)}] = {{")
    for i in range(0, len(pw), 16):
        f.c.append("    " + ", ".join(f"0x{w:04X}" for w in pw[i:i + 16]) + ",")
    f.c += ["};", ""]
    f.c.append(f"const picture_t {name} = {{{pic.w}, {pic.h}, {len(pic.tiles)}, {pal_base + pic.n_fixed}, "
               f"{len(free)}, {name}_tiles, {name}_map, {name}_pals}};")
    f.c.append("")
    f.h.append(f"extern const picture_t {name}; /* {doc}: {pic.w} x {pic.h} cells, {len(pic.tiles)} tiles */")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--preview", type=Path, help="write PNG previews here")
    args = ap.parse_args()
    f = CFile("pictures", ["../picture.h"])
    rgb, dither = title()
    pic = genimage.convert(rgb, free=3, fixed=[genpal.FIRE], dither=dither)
    emit(f, "pic_title", pic, 0, "the title, PAL0 fixed and PAL1-3")
    print(f"title: {len(pic.tiles)} tiles")
    if args.preview:
        args.preview.mkdir(parents=True, exist_ok=True)
        Image.fromarray(pic.rgb).resize((640, 448), Image.NEAREST).save(args.preview / "pic_title.png")
    f.write()


if __name__ == "__main__":
    main()
