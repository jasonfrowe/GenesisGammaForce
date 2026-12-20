#!/usr/bin/env python3
"""Arranges one of MegaGammaForce's hand-made OPL2 modules for the Genesis.

MegaGammaForce's Victory track wasn't composed by the generator but written by hand in Furnace
(OPL2, music/fur_levels/Victory.fur). It uses the generator's layout all the same: the seven roles
on the composer's channels and the RPTracker bank's instrument numbers, which this repo's bank
(musicgen/genbank.py) shares. So its notes go through the same arranger as the composed tracks
(musicgen/genesis.py) and come out as music/fur/<Name>.fur and res/music/<Name>.vgm.

    python3 gtools/arrange_fur.py Victory [--scratch]

Once the user has mastered the .fur, rerun only with --scratch: the normal run overwrites both.
"""

import argparse
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import generate_music as gm  # noqa: E402
from musicgen import compose, genesis  # noqa: E402
from musicgen.furreader import read_fur  # noqa: E402
from musicgen.furwriter import write_fur  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("name", help="the module's name in MegaGammaForce's music/fur_levels, e.g. Victory")
    ap.add_argument("--mgf", default=str(ROOT.parent.parent / "rp6502" / "MegaGammaForce"))
    ap.add_argument("--scratch", action="store_true", help="write to music/scratch/ instead")
    args = ap.parse_args()
    src = Path(args.mgf) / "music" / "fur_levels" / f"{args.name}.fur"
    song = read_fur(src)
    used = {c for c in range(song.channels) for o in song.orders[c] if song.patterns.get((c, o))}
    unused = used - set(compose.ROLE_TO_CHANNEL.values())
    if unused:
        print(f"{src.name}: channels {sorted(unused)} have notes but no role; they are dropped")
    out = genesis.arrange(song, compose.ROLE_TO_CHANNEL,
                          comment=f"Arranged by gtools/arrange_fur.py from MegaGammaForce's hand-made {src.name}")
    fur_dir = gm.SCRATCH_DIR if args.scratch else ROOT / "music" / "fur"
    vgm_dir = gm.SCRATCH_DIR if args.scratch else gm.DEFAULT_VGM_OUT_DIR
    fur_dir.mkdir(parents=True, exist_ok=True)
    fur_path = fur_dir / f"{args.name}.fur"
    write_fur(str(fur_path), out)
    print(f"{args.name} -> {fur_path}  ({len(song.orders[0])} orders of {song.pattern_len} rows, speed {song.speed})")
    gm._validate_with_furnace(fur_path)
    gm._export_vgm(fur_path, vgm_dir / f"{args.name}.vgm")
    return 0


if __name__ == "__main__":
    sys.exit(main())
