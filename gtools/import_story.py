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
from PIL import Image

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
    for n in sorted(scenes):
        sc = scenes[n]
        name = sc["picture"]
        if name in HIRES and name not in hires:
            art, box, size = HIRES[name]
            img = Image.open(STORY / "art" / art).convert("RGB")
            rgb = np.asarray((img.crop(box) if box else img).resize(size, Image.LANCZOS))
            p = genimage.convert(rgb, free=3, fixed=[genpal.FIRE], dither=0.6, smooth=SMOOTH)
            f.c += [f"static const picture_t hi_{name} = {emit(f, f'hi_{name}', p, [0, 1, 2, 3], '', static=True)};", ""]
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
        rate, chans = ANIMS.get(name, (0, [])) if name not in hires else (0, [])
        heads = ", ".join(f'"{h}"' for h in sc["headers"]) or "NULL, NULL"
        f.c.append(f"    {{{'{NULL, NULL, NULL, 0}' if name in hires else pic('pic_' + name)}, "
                   f"{'&hi_' + name if name in hires else 'NULL'}, {{{heads}}}, pages{n}, {len(sc['pages'])}, "
                   f"{'anim_' + name if chans else 'NULL'}, {len(chans)}, {rate}}}, /* {n} */")
    f.c.append("};")
    f.write()
    print(f"story: {len(scenes)} scenes, {sum(len(s['pages']) for s in scenes.values())} pages, "
          f"at most {most} tiles (7800's), {hi_most} (full resolution)")


if __name__ == "__main__":
    main()
