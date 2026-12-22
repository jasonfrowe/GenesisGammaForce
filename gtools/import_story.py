#!/usr/bin/env python3
"""The cutscenes: story/script.txt and story/panels/ -> src/gen/story.c, .h.

    .venv/bin/python gtools/import_story.py [--preview out/preview]

The pictures are AtariGammaForce's, 160 x 96 with pixels twice as wide as
tall, in at most 15 of the Atari 7800's colours: one Genesis palette holds
each whole; or, where HIRES names one, drawn again at 320 x 128 from
story/art/ by genimage.py. The portraits are import_pictures.py's. Every 7800 colour keeps an entry of its
own, even where two round to the same Genesis colour, because the palette
animations (ANIMS, as in AtariGammaForce's tools/gen_cutscenes.py) change
one colour and not the other. src/cutscene.c plays them.
"""

import argparse
import json
import re
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

import genimage
import genpal
from import_mgf import CFile, dedupe
from import_pictures import emit

ROOT = Path(__file__).resolve().parents[1]
STORY = ROOT / "story"
RGB = [tuple(c) for c in json.loads((STORY / "panels" / "a7800_ntsc_palette.json").read_text())["rgb"]]
PAL = np.array(RGB, dtype=float)

WHO = {"thorne": 0, "maya": 1, "sector": 2, "gamma": 2}
COLS = 36
LINES = {"full": 9, "briefing": 9}  # with the callsign's

# Pictures drawn again at full resolution, in three palettes of their own
# (and PAL0): story/art/<file>, the box cut from it (or all of it), and the
# size it is shown at, 320 wide and 128 tall at most. Act 3's is
# AtariGammaForce's concept art, 5:2; the others were drawn for this port,
# 10:3 as the 7800's were. A picture not here is the 7800's, 160 x 96.
WIDE = (320, 96)
HIRES = {
    "act3": ("gamma_prime_corona_battle.jpg", (0, 100, 1376, 650), (320, 128)),
    **{n: (f"{n}.jpg", None, WIDE) for n in ("prologue", "act1", "act2", "epilogue", "neon_spires", "iron_tide",
                                            "scorched_sands", "frozen_strait", "tranquility")},
}
SMOOTH = 1.5  # genimage.convert's: against blocks in the skies' gradients
SMOOTH_BY = {"act3": 0.0}  # all fire and detail: smoothing only blurs it into blocks


# Colour animations in the full-resolution pictures, in place of the 7800's
# ANIMS: what moves gets a palette entry of its own (genimage's reserve).
# A picture's: (frames a step, [animation, ...]); an animation picks pixels
# in boxes (x0, y0, x1, y1 on the 320 x 96 or 128 picture), but not in
# `exclude`, that pass `test` (on 0-255 r, g, b), and gives them one colour,
# their mean; or, split ("y" or "x" in bands, "scatter" in 2 x 2 specks),
# one each, the sequence starting a share later for each (a chase, a
# twinkle). A step is a brightness (times the colour) or Genesis levels.
def _red(r, g, b): return (r > 120) & (r > 1.8 * g) & (r > 1.5 * b)
def _cyan(r, g, b): return (b > 150) & (g > 150) & (r < 0.9 * g)
def _orange(r, g, b): return (r > 170) & (g > 70) & (g < 200) & (b < 110) & (r > 1.2 * g)
def _yellow(r, g, b): return (r > 170) & (g > 150) & (b < 150)
def _green(r, g, b): return (g > 110) & (g > 1.4 * r) & (g > 1.2 * b)
def _pink(r, g, b): return (r > 170) & (b > 140) & (g < 150)
def _hot(r, g, b): return (r > 230) & (g > 200)
def _bright(r, g, b): return (r + g + b > 560)


PULSE = [1.0, 1.0, 0.9, 0.75, 0.6, 0.75, 0.9]
SHIP = (118, 48, 206, 96)  # the prologue's
NIGHT = (1, 1, 2)
ANIMATE = {
    # the launch: the hangar's lights blink red, then amber, then show
    # green a while, and again (the user's: only these in the hangar)
    "prologue": (4, [
        dict(boxes=[(0, 0, 320, 96)], exclude=[SHIP], test=_red,
             once=[(7, 1, 1)] * 3 + [(2, 0, 0)], times=8,
             then=[(7, 5, 1)] * 3 + [(2, 1, 0)], then_times=4, end=[(1, 7, 2)] * 24),
    ]),
    # the climb: the plume flickers, the station's beacons blink
    "act1": (3, [
        dict(boxes=[(138, 60, 186, 96)], test=_bright, seq=[1.0, 0.85, 1.0, 0.7, 1.0, 0.9]),
        dict(boxes=[(210, 0, 300, 50)], test=_orange, seq=[1.0] * 12 + [0.3] * 4),
    ]),
    # the deep field: the hive's green glow pulses, its beams shimmer
    "act2": (4, [
        dict(boxes=[(205, 0, 320, 96)], test=_green, seq=PULSE),
        dict(boxes=[(100, 0, 320, 96)], test=_pink, split=("scatter", 2), seq=[1.0, 0.7]),
    ]),
    # the corona: Gamma Prime's core pulses
    "act3": (3, [
        dict(boxes=[(205, 40, 235, 65)], test=_hot, seq=PULSE),
    ]),
    # the grid back on: the night side's cities light up, a group at a
    # time; the Sun's loops flicker
    "epilogue": (4, [
        dict(boxes=[(245, 0, 300, 96)], test=_orange, split=("scatter", 2),
             seqs=[[NIGHT] * 40 + [0.5, NIGHT, 0.7, NIGHT, NIGHT, 0.8, 0.9, 1.0],
                   [NIGHT] * 70 + [0.5, NIGHT, 0.7, NIGHT, 0.8, NIGHT, 0.9, 1.0]], hold=True),
        dict(boxes=[(60, 0, 110, 96)], test=_hot, seq=[1.0, 0.85, 1.0, 1.0, 0.9, 1.0]),
    ]),
    # the briefings: the city's windows twinkle and its signs flicker; the
    # sunset glitters on the sea; the crawler's eye
    # and the rail bases' beacons
    "neon_spires": (4, [
        dict(boxes=[(0, 0, 320, 96)], exclude=[(100, 36, 210, 96)], test=_yellow, split=("scatter", 2),
             seq=[1.0] * 6 + [0.5, 0.3, 0.5]),
        dict(boxes=[(40, 36, 60, 60), (92, 28, 108, 52), (260, 56, 276, 72)], test=_pink,
             seq=[1.0] * 3 + [0.4, 1.0, 0.4] + [1.0] * 6),
    ]),
    "iron_tide": (4, [
        dict(boxes=[(205, 41, 300, 62)], test=lambda r, g, b: _orange(r, g, b) | _yellow(r, g, b),
             split=("scatter", 2), seq=[1.0, 0.7, 1.0, 0.85]),
    ]),
    "frozen_strait": (4, [
        dict(boxes=[(140, 0, 200, 30)], test=_red, seq=PULSE),
    ]),
    "tranquility": (4, [
        dict(boxes=[(66, 30, 78, 42), (240, 26, 290, 46)], test=_red, seq=[1.0] * 10 + [0.25] * 6),
    ]),
}
MAX_ANIMS = 8  # cutscene.c's step[]


# Painted out of the user's art before it is converted: in a box (on the
# 320-wide picture), the pixels that pass a test, grown a little, filled in
# from each side along the row, following a slope (the rails').
PAINT_OUT = {
    # the glowing figure-eight over the rails: it read as odd
    "scorched_sands": [((236, 40, 284, 72),
                        lambda r, g, b: (g > 150) & (r > 180) & (b < g - 40) & (g > 0.75 * r), 1 / 16)],
}


def paint_out(name, img):
    if name not in PAINT_OUT:
        return img
    im = np.asarray(img).astype(float)
    out = im.copy()
    s = im.shape[1] / 320
    for (bx0, by0, bx1, by1), test, slope in PAINT_OUT[name]:
        x0, y0, x1, y1 = (int(v * s) for v in (bx0, by0, bx1, by1))
        m = np.zeros(im.shape[:2], dtype=np.uint8)
        sub = im[y0:y1, x0:x1]
        m[y0:y1, x0:x1] = test(sub[..., 0], sub[..., 1], sub[..., 2]) * 255
        m = np.asarray(Image.fromarray(m).filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.MaxFilter(9))) > 0
        for y in range(y0 - 20, y1 + 20):
            xs = np.where(m[y])[0]
            for run in np.split(xs, np.where(np.diff(xs) > 1)[0] + 1) if len(xs) else []:
                a, b = run[0] - 1, run[-1] + 1
                for x in run:
                    t = (x - a) / (b - a)
                    ya, yb = int(round(y - slope * (x - a))), int(round(y + slope * (b - x)))
                    out[y, x] = (1 - t) * im[ya, a] + t * im[yb, b]
    return Image.fromarray(out.astype(np.uint8))


def animations(name, rgb):
    """A picture's animations: the reserve map for genimage, each one's
    colour, and its sequence as Genesis levels (and whether it holds its
    last)."""
    rate, specs = ANIMATE.get(name, (0, []))
    h, w = rgb.shape[:2]
    r, g, b = (rgb[..., i].astype(float) for i in range(3))
    yy, xx = np.mgrid[0:h, 0:w]
    reserve = np.zeros((h, w), dtype=int)
    colours, seqs = [], []
    for sp in specs:
        m = np.zeros((h, w), dtype=bool)
        for x0, y0, x1, y1 in sp["boxes"]:
            m[y0:y1, x0:x1] = True
        for x0, y0, x1, y1 in sp.get("exclude", []):
            m[y0:y1, x0:x1] = False
        m &= sp["test"](r, g, b) & (reserve == 0)
        kind, k = sp.get("split", (None, 1))
        if kind == "y" or kind == "x":
            v = yy if kind == "y" else xx
            lo, hi = v[m].min(), v[m].max() + 1
            part = np.minimum((v - lo) * k // max(1, hi - lo), k - 1)
        elif kind == "scatter":
            part = ((xx // 2) * 7 + (yy // 2) * 13) % k
        else:
            part = np.zeros((h, w), dtype=int)
        for j in range(k):
            mj = m & (part == j)
            if not mj.any():
                sys.exit(f"{name}: an animation picks no pixels ({sp['boxes']}, part {j})")
            base = genpal.q(tuple(int(v) for v in rgb[mj].mean(0)))
            if "seqs" in sp:
                seq = sp["seqs"][j]
            elif "times" in sp:
                seq = sp["once"] * sp["times"] + sp["then"] * sp["then_times"] + sp["end"]
            else:
                seq = sp["seq"]
                shift = len(seq) * j // k
                if sp.get("reverse"):
                    shift = -shift
                seq = seq[shift:] + seq[:shift]
            lv = [tuple(st) if isinstance(st, tuple) else tuple(min(7, round(c * st)) for c in base) for st in seq]
            reserve[mj] = len(colours) + 1
            colours.append(lv[0])
            seqs.append((lv, sp.get("hold", False)))
            print(f"    {name} animation {len(colours)}: {int(mj.sum())} pixels, {base}")
    assert len(colours) <= MAX_ANIMS, name
    return rate, reserve, colours, seqs


def _hold(color, steps):
    return [color] * steps


def _chase(colors, phase):
    n = len(colors)
    return [colors[(phase - i) % n] for i in range(n)]


# AtariGammaForce's palette animations: a 7800 colour, and the colours it
# runs through, a step every "rate" frames. "loop" repeats, "once" holds its
# last.
ANIMS = {
    # the launch: the lights blink red, then amber, then hold green; the
    # rails' coils chase toward the tube's mouth
    "prologue": (4, [
        (0x46, "once", [0x46, 0x46, 0x46, 0x42] * 11 + [0x2A, 0x2A, 0x2A, 0x24] * 6 + [0xCB]),
        (0x9E, "loop", _chase([0x9E, 0x98, 0x93], 0)),
        (0x98, "loop", _chase([0x9E, 0x98, 0x93], 1)),
        (0x93, "loop", _chase([0x9E, 0x98, 0x93], 2)),
    ]),
    # the climb: the plume flickers, the station's beacons blink
    "act1": (3, [
        (0x9E, "loop", [0x9E, 0x9E, 0x9C, 0x9E, 0x9F, 0x9E, 0x9C, 0x9E]),
        (0x37, "loop", _hold(0x37, 12) + _hold(0x33, 4)),
    ]),
    # the deep field: the hive's eye pulses, its web shimmers
    "act2": (4, [
        (0x3C, "loop", [0x3C, 0x3C, 0x3D, 0x3E, 0x3F, 0x3E, 0x3D, 0x3C,
                        0x3B, 0x3A, 0x39, 0x38, 0x38, 0x39, 0x3A, 0x3B]),
        (0x54, "loop", _hold(0x54, 8) + [0x55, 0x56, 0x58, 0x56, 0x55] + _hold(0x54, 3)),
    ]),
    # the grid back on: the night side's cities light up, a group at a time
    "epilogue": (4, [
        (0x2C, "once", _hold(0x91, 40) + [0x22, 0x91, 0x24, 0x91, 0x91, 0x26, 0x28, 0x2A, 0x2C]),
        (0x1D, "once", _hold(0x91, 70) + [0x12, 0x91, 0x14, 0x91, 0x16, 0x91, 0x18, 0x1A, 0x1D]),
    ]),
    # the corona: the hot rim and the prominences' cores flare, Gamma Prime's
    # core pulses, the prisms glint
    "act3": (3, [
        (0x2E, "loop", [0x2E, 0x2E, 0x2E, 0x2F, 0x3F, 0x2F, 0x2E, 0x2E,
                        0x2E, 0x2D, 0x2C, 0x2D, 0x2E, 0x2E, 0x2E, 0x2E]),
        (0x3A, "loop", [0x3A, 0x3A, 0x3B, 0x3C, 0x3D, 0x3C, 0x3B, 0x3A,
                        0x3A, 0x39, 0x38, 0x38, 0x39, 0x3A, 0x3A, 0x3A]),
        (0x0F, "loop", _hold(0x0F, 12) + [0x1F, 0x1E, 0x1D, 0x1E, 0x1F] + _hold(0x0F, 15)),
        (0x9C, "loop", _hold(0x9C, 26) + [0x9E, 0x0F, 0x9E, 0x9C] + _hold(0x9C, 2)),
    ]),
}


def snap(path, size):
    """A picture as 7800 colour bytes."""
    img = Image.open(path).convert("RGB")
    if img.size != size:
        sys.exit(f"{path}: {img.size}, not {size}")
    flat = np.asarray(img).reshape(-1, 3).astype(float)
    d = (((flat[:, None, :] - PAL[None]) ** 2) * np.array([3.0, 4.0, 2.0])).sum(axis=2)
    return d.argmin(axis=1).reshape(size[1], size[0])


def convert(f, sym, path, size, preview):
    """A picture's tiles, palette and map; returns its colours in order."""
    codes = snap(path, size)
    used = sorted(set(codes.ravel().tolist()))
    if len(used) > 15:
        sys.exit(f"{path}: {len(used)} colours, more than 15")
    px = np.zeros(codes.shape, dtype=np.uint8)
    for i, c in enumerate(used):
        px[codes == c] = i + 1
    px = np.repeat(px, 2, axis=1)
    h, w = px.shape
    cells = [px[y:y + 8, x:x + 8] for y in range(0, h, 8) for x in range(0, w, 8)]
    uniq, idx = dedupe(cells)
    f.tiles(f"{sym}_tiles", uniq)
    f.words(f"{sym}_map", idx, f"{w // 8} x {h // 8} cells")
    f.words(f"{sym}_pal", [0] + [genpal.vdp(RGB[c]) for c in used] + [0] * (15 - len(used)))
    if preview:
        lut = np.array([(0, 0, 0)] + [genpal.shown(RGB[c]) for c in used], dtype=np.uint8)
        a = np.asarray(Image.open(path).convert("RGB").resize((w, h), Image.NEAREST))
        Image.fromarray(np.vstack([a, lut[px]])).save(Path(preview) / f"story_{sym}.png")
    print(f"  {sym}: {len(used)} colours, {len(uniq)} tiles")
    return used, len(uniq)


def wrap(par):
    lines, cur = [], ""
    for w in par.split():
        if cur and len(cur) + len(w) + 1 > COLS:
            lines.append(cur)
            cur = w
        else:
            cur = f"{cur} {w}" if cur else w
    return lines + [cur] if cur else lines


def parse():
    """The script: scene -> kind, picture, headers, pages of (who, lines)."""
    scenes, cur, page = {}, None, None
    for line in (STORY / "script.txt").read_text().splitlines():
        line = line.strip()
        if line.startswith("#"):
            continue
        if m := re.match(r"== (\d+) (full|briefing) (.*)", line):
            parts = [p.strip() for p in m[3].split("|")]
            cur = scenes[int(m[1])] = {"kind": m[2], "picture": parts[-1], "headers": parts[:-1], "pages": []}
            page = None
        elif m := re.match(r">> (\w+): (.*)", line):
            page = (m[1], m[2], [[]])
            cur["pages"].append(page)
        elif page and line:
            page[2][-1].append(line)
        elif page and page[2][-1]:
            page[2].append([])
    for n, sc in scenes.items():
        out = []
        for who, call, pars in sc["pages"]:
            lines = [call]
            for i, p in enumerate(q for q in pars if q):
                lines += ([""] if i else []) + wrap(" ".join(p))
            cap = LINES["briefing" if sc["kind"] == "briefing" and who != "sector" else "full"]
            if len(lines) > cap or any(len(l) > COLS for l in lines):
                sys.exit(f"scene {n}: a page of {len(lines)} lines (room for {cap}), or a line over {COLS}: {lines}")
            text = "\n".join(lines).upper()
            if bad := {c for c in text if c != "\n" and not 32 <= ord(c) < 96}:
                sys.exit(f"scene {n}: no glyphs for {bad}")
            out.append((WHO[who] if sc["kind"] == "briefing" else 2, text))
        sc["pages"] = out
        assert sc["kind"] == "full" or [len(h) <= 14 for h in sc["headers"]] == [True, True], n
    return scenes


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--preview")
    args = ap.parse_args()
    if args.preview:
        Path(args.preview).mkdir(parents=True, exist_ok=True)
    f = CFile("story", ["../story.h"])
    scenes = parse()
    assert sorted(scenes) == list(range(1, 11)), sorted(scenes)
    most = hi_most = 0
    hires = {}
    hi_anims = {}
    for n in sorted(scenes):
        sc = scenes[n]
        name = sc["picture"]
        if name in HIRES and name not in hires:
            art, box, size = HIRES[name]
            img = paint_out(name, Image.open(STORY / "art" / art).convert("RGB"))
            rgb = np.asarray((img.crop(box) if box else img).resize(size, Image.LANCZOS))
            rate, reserve, colours, seqs = animations(name, rgb)
            p = genimage.convert(rgb, free=3, fixed=[genpal.FIRE], dither=0.6, smooth=SMOOTH_BY.get(name, SMOOTH),
                                 reserve=reserve, reserved=colours)
            f.c += [f"static const picture_t hi_{name} = {emit(f, f'hi_{name}', p, [0, 1, 2, 3], '', static=True)};", ""]
            rows = []
            for i, (lv, hold) in enumerate(seqs):
                f.words(f"anim_{name}{i}", [(c[2] << 9) | (c[1] << 5) | (c[0] << 1) for c in lv])
                rows.append(f"{{anim_{name}{i}, {len(lv)}, {15 - len(seqs) + i + 1}, {'TRUE' if hold else 'FALSE'}}}")
            if rows:
                f.c += [f"static const story_anim_t anim_{name}[] = {{{', '.join(rows)}}};", ""]
            hi_anims[name] = (rate, len(rows))
            hires[name] = len(p.tiles)
            hi_most = max(hi_most, len(p.tiles))
            print(f"  hi_{name}: {len(p.tiles)} tiles")
            if args.preview:
                Image.fromarray(p.rgb).resize((size[0] * 2, size[1] * 2), Image.NEAREST).save(Path(args.preview) / f"story_hi_{name}.png")
        if name not in hires:
            used, count = convert(f, f"pic_{name}", STORY / "panels" / f"{name}.png", (160, 96), args.preview)
            most = max(most, count)
            rate, chans = ANIMS.get(name, (0, []))
            rows = []
            for i, (color, mode, seq) in enumerate(chans):
                f.words(f"anim_{name}{i}", [genpal.vdp(RGB[c]) for c in seq])
                rows.append(f"{{anim_{name}{i}, {len(seq)}, {used.index(color) + 1}, "
                            f"{'TRUE' if mode == 'once' else 'FALSE'}}}")
            if rows:
                f.c += [f"static const story_anim_t anim_{name}[] = {{{', '.join(rows)}}};", ""]
        f.c.append(f"static const story_page_t pages{n}[] = {{")
        for who, text in sc["pages"]:
            t = text.replace("\\", "\\\\").replace('"', '\\"').replace("\n", '\\n"\n     "')
            f.c.append(f'    {{{who}, "{t}"}},')
        f.c += ["};", ""]
    f.define("PICTURE_TILES", most, "the most in one, of the 7800's")
    f.define("HIRES_TILES", hi_most, "the most in one, of the full-resolution ones")
    f.h.append("extern const story_scene_t story_scenes[%d];" % len(scenes))
    pic = lambda s: f"{{{s}_tiles, {s}_map, {s}_pal, {s.upper()}_TILES_TILES}}"
    f.c.append(f"const story_scene_t story_scenes[{len(scenes)}] = {{")
    for n in sorted(scenes):
        sc = scenes[n]
        name = sc["picture"]
        if name in hires:
            rate, n_anim = hi_anims[name]
        else:
            rate, chans = ANIMS.get(name, (0, []))
            n_anim = len(chans)
        heads = ", ".join(f'"{h}"' for h in sc["headers"]) or "NULL, NULL"
        f.c.append(f"    {{{'{NULL, NULL, NULL, 0}' if name in hires else pic('pic_' + name)}, "
                   f"{'&hi_' + name if name in hires else 'NULL'}, {{{heads}}}, pages{n}, {len(sc['pages'])}, "
                   f"{'anim_' + name if n_anim else 'NULL'}, {n_anim}, {rate}}}, /* {n} */")
    f.c.append("};")
    f.write()
    print(f"story: {len(scenes)} scenes, {sum(len(s['pages']) for s in scenes.values())} pages, "
          f"at most {most} tiles (7800's), {hi_most} (full resolution)")


if __name__ == "__main__":
    main()
