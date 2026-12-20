#!/usr/bin/env python3
"""Generate Furnace (.fur) projects of Genesis (YM2612 + SN76489) music for GenesisGammaForce.

MegaGammaForce's composer (musicgen/compose.py, silvergun.py, arcade.py: styles 0-13, see
--style) writes the notes; musicgen/genesis.py arranges them for the Genesis channels, with
patches from Furnace's OPN instrument library (musicgen/genbank.py, musicgen/fui/). Open the
.fur in Furnace to master it (volumes, patches, PSG parts); --export-vgm also renders
res/music/<Track>.vgm with Furnace's headless exporter, which rescomp turns into XGM2.

Output: music/fur/<Track>.fur (the editable source), res/music/<Track>.vgm (what the ROM plays).
FM6 is left free for XGM2's PCM (sound effects); PSG squares 1-3 are left free for your parts.

Usage:
  python3 gtools/generate_music.py --list
  python3 gtools/generate_music.py --track stage1 --style 11 --scratch --export-vgm
  python3 gtools/generate_music.py --track boss --seed 1234 --export-vgm
  python3 gtools/generate_music.py --track all --from-manifest --export-vgm

Every run prints a "regenerate:" command. --vol/--patch take 7 comma-separated values in
lead,arp,bass,pad,kick,snare,hat order: --vol offsets on the composer's 0-63 scale (FM columns
are that x2, PSG /4), --patch hex bank indices (00-7F GM programs, 80-A8 their variants,
A9-FF drums; genbank.resolve says which patch each plays). Furnace's instrument list names
every instrument "<index> <patch>". --scratch writes to music/scratch/ (gitignored) and
leaves the manifest (gtools/music_manifest.json) alone.
"""

from __future__ import annotations

import argparse
import dataclasses
import datetime
import json
import random
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from musicgen import compose, tracks  # noqa: E402
from musicgen.furwriter import write_fur  # noqa: E402
from musicgen import genesis  # noqa: E402


def load_bank():
    return []  # Genesis patches are looked up per index by genbank; the composer only needs indices

import os  # noqa: E402

FURNACE_BIN = os.environ.get("FURNACE", "/Applications/Furnace.app/Contents/MacOS/furnace")
ROOT = Path(__file__).resolve().parent.parent
MUSIC_DIR = ROOT / "music"
# music/fur/ holds the tracked, editable .fur files; res/music/ the VGMs the ROM is built from
# (named by tracks.py's `resource`). --scratch writes both to music/scratch/ (gitignored).
DEFAULT_OUT_DIR = MUSIC_DIR / "fur"
DEFAULT_VGM_OUT_DIR = ROOT / "res" / "music"
SCRATCH_DIR = MUSIC_DIR / "scratch"  # gitignored; never loaded by the build

# lead, arp, bass, pad, kick, snare, hat -- the canonical order --vol/--patch
# values are given/printed in, taken directly from compose.py's role->channel
# mapping so it can never drift out of sync with the actual role set.
ROLE_ORDER = list(compose.ROLE_TO_CHANNEL.keys())
MANIFEST = Path(__file__).resolve().parent / "music_manifest.json"


def _load_manifest() -> dict:
    if MANIFEST.exists():
        return json.loads(MANIFEST.read_text())
    return {}


def _record(spec, seed: int, style: int, vol_overrides: dict, ins: dict, exported: bool) -> None:
    bpm = spec.mood.bpm if spec.mood.bpm != tracks.resolve(spec.resource).mood.bpm else None
    prog = ins.get("_prog")
    prog_str = f"{prog[0]},{prog[1]}" if prog else None
    """Remember exactly how a track was made, so it can be rebuilt or tweaked
    later: see --from-manifest."""
    vol_str = ",".join(str(vol_overrides.get(role, 0)) for role in ROLE_ORDER)
    patch_str = ",".join(f"{ins[role]:02X}" for role in ROLE_ORDER)
    m = _load_manifest()
    m[spec.resource] = {
        "seed": seed,
        "style": style,
        "style_name": compose.STYLE_NAMES[style],
        "vol": vol_str,
        "patch": patch_str,
        "roles": ",".join(ROLE_ORDER),
        "mood": {k: v for k, v in vars(spec.mood).items()},
        "prog": prog_str,
        "bpm": bpm,
        "exported_vgm": exported,
        "date": datetime.date.today().isoformat(),
        "command": (f"python3 gtools/generate_music.py --track {spec.aliases[0]} --seed {seed} "
                    f"--style {style} --vol {vol_str} --patch {patch_str}"
                    + (f" --prog {prog_str}" if prog_str else "") + (f" --bpm {bpm:g}" if bpm else "")
                    + " --export-vgm"),
    }
    MANIFEST.write_text(json.dumps(m, indent=2) + "\n")
    print(f"  recorded in {MANIFEST}")


def _parse_vol(spec: str) -> dict:
    parts = [p.strip() for p in spec.split(",")]
    if len(parts) != len(ROLE_ORDER):
        raise ValueError(f"--vol needs {len(ROLE_ORDER)} comma-separated values ({','.join(ROLE_ORDER)}), got {len(parts)}")
    try:
        values = [int(p) for p in parts]
    except ValueError:
        raise ValueError(f"--vol values must be integers, got {spec!r}")
    return dict(zip(ROLE_ORDER, values))


def _parse_patch(spec: str) -> dict:
    parts = [p.strip() for p in spec.split(",")]
    if len(parts) != len(ROLE_ORDER):
        raise ValueError(f"--patch needs {len(ROLE_ORDER)} comma-separated hex values ({','.join(ROLE_ORDER)}), got {len(parts)}")
    try:
        values = [int(p, 16) for p in parts]
    except ValueError:
        raise ValueError(f"--patch values must be 2-digit hex bytes (e.g. FD), got {spec!r}")
    for v in values:
        if not (0 <= v <= 255):
            raise ValueError(f"--patch value {v:#x} out of range 00-FF")
    return dict(zip(ROLE_ORDER, values))


def _furnace(args: list, ok=None, tries: int = 3) -> subprocess.CompletedProcess:
    """Run headless Furnace. It now and then aborts on its own (2 runs in 45 on 2026-12-19,
    files that then load fine), so a run that crashes is tried again."""
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
    for attempt in range(tries):
        r = subprocess.run([FURNACE_BIN, "-loglevel", "error", *args], capture_output=True, text=True,
                           timeout=120, env=env)
        if r.returncode == 0 and (ok is None or ok(r)):
            return r
        if attempt + 1 < tries:
            print(f"  (Furnace exited {r.returncode}; retrying)")
    return r


def _validate_with_furnace(path: Path) -> None:
    if not Path(FURNACE_BIN).exists():
        print(f"  (skipping validation: Furnace not found at {FURNACE_BIN})")
        return
    result = _furnace(["-info", str(path)])
    text = result.stdout + result.stderr
    real_errors = [
        line for line in text.splitlines()
        if "ERROR" in line and "could not bind text domain" not in line
    ]
    if real_errors or "SONG INFORMATION" not in text:
        print(f"  WARNING: Furnace validation of {path.name} looked wrong:")
        for line in text.splitlines():
            if line.strip():
                print(f"    {line}")
    else:
        print("  validated OK (furnace -info)")


def _export_vgm(fur_path: Path, vgm_path: Path) -> None:
    if not Path(FURNACE_BIN).exists():
        print(f"  WARNING: can't export VGM, Furnace not found at {FURNACE_BIN}")
        return
    vgm_path.parent.mkdir(parents=True, exist_ok=True)
    # Export beside the target and move it into place only when it worked, so a failed run
    # never leaves a broken res/music/*.vgm behind.
    tmp = vgm_path.with_name(vgm_path.stem + ".tmp.vgm")
    tmp.unlink(missing_ok=True)
    result = _furnace(["-subsong", "0", "-loops", "1", "-vgmout", str(tmp), str(fur_path)],
                      ok=lambda r: tmp.exists() and tmp.stat().st_size > 0)
    if tmp.exists() and tmp.stat().st_size > 0:
        tmp.replace(vgm_path)
    tmp.unlink(missing_ok=True)
    text = result.stdout + result.stderr
    real_errors = [
        line for line in text.splitlines()
        if "ERROR" in line and "could not bind text domain" not in line
    ]
    if real_errors or not vgm_path.exists() or vgm_path.stat().st_size == 0:
        print(f"  WARNING: VGM export of {fur_path.name} failed:")
        for line in text.splitlines():
            if line.strip():
                print(f"    {line}")
        return
    size = vgm_path.stat().st_size
    print(f"  exported VGM -> {vgm_path} ({size} bytes)")
    _check_xgm2(vgm_path)


def _check_xgm2(vgm_path: Path) -> None:
    """Convert with SGDK's xgm2tool, as rescomp will, to catch a VGM it cannot take."""
    gdk = os.environ.get("GDK") or str(ROOT.parent / "SGDK")
    tool = Path(gdk) / "bin" / "xgm2tool.jar"
    java = Path("/opt/homebrew/opt/openjdk/bin/java")
    if not tool.exists():
        print(f"  (skipping XGM2 check: {tool} not found)")
        return
    out = vgm_path.with_suffix(".xgc.tmp")
    r = subprocess.run([str(java) if java.exists() else "java", "-jar", str(tool), str(vgm_path), str(out), "-s"],
                       capture_output=True, text=True, timeout=120)
    if r.returncode != 0 or not out.exists():
        print(f"  WARNING: xgm2tool could not convert {vgm_path.name}:\n{r.stdout}{r.stderr}")
    else:
        print(f"  XGM2 OK ({out.stat().st_size} bytes compiled)")
    out.unlink(missing_ok=True)


def generate_one(spec: "tracks.TrackSpec", seed: int, bank, out_dir: Path,
                  export_vgm: bool = False, vgm_out_dir: Path = DEFAULT_VGM_OUT_DIR,
                  vol_overrides: dict = None, patch_overrides: dict = None, style: int = compose.STYLE_KRAFTWERK,
                  record: bool = True, prog: tuple = None) -> Path:
    # Scratch takes (record=False) are named for what made them, so several sit side by side.
    stem = spec.resource if record else f"{spec.resource}-{compose.STYLE_NAMES[style]}-{seed}"
    song, ins = compose.generate_track(
        name=f"{spec.resource} - {spec.description}", mood=spec.mood, seed=seed, bank=bank,
        vol_overrides=vol_overrides, patch_overrides=patch_overrides, style=style, prog_override=prog,
    )
    song = genesis.arrange(song, compose.ROLE_TO_CHANNEL,
                           comment=f"Generated by gtools/generate_music.py: track {spec.resource}, seed {seed}, "
                                   f"style {style} ({compose.STYLE_NAMES[style]})")
    out_dir.mkdir(parents=True, exist_ok=True)
    out_path = out_dir / f"{stem}.fur"
    write_fur(str(out_path), song)
    print(f"{spec.resource} ({', '.join(spec.aliases)}) -> {out_path}  [seed={seed}, style={style} ({compose.STYLE_NAMES[style]})]  {spec.description}")
    _validate_with_furnace(out_path)
    if export_vgm:
        _export_vgm(out_path, vgm_out_dir / f"{stem}.vgm")

    vol_overrides = vol_overrides or {}
    vol_str = ",".join(str(vol_overrides.get(role, 0)) for role in ROLE_ORDER)
    patch_str = ",".join(f"{ins[role]:02X}" for role in ROLE_ORDER)
    prog_ab = ins.get("_prog")
    extra = (f" --prog {prog_ab[0]},{prog_ab[1]}" if prog_ab else "")
    if spec.mood.bpm != tracks.resolve(spec.resource).mood.bpm:
        extra += f" --bpm {spec.mood.bpm:g}"
    print(f"  regenerate: python3 gtools/generate_music.py --track {spec.aliases[0]} --seed {seed} --style {style} "
          f"--vol {vol_str} --patch {patch_str}{extra}" + ("" if record else " --scratch"))
    if record:
        _record(spec, seed, style, vol_overrides, ins, export_vgm)
    return out_path


def _with_bpm(spec, bpm):
    """The track with its tempo replaced, or unchanged when bpm is None."""
    if not bpm:
        return spec
    return dataclasses.replace(spec, mood=dataclasses.replace(spec.mood, bpm=float(bpm)))


def cmd_list() -> None:
    for spec in tracks.TRACKS:
        aliases = ", ".join(spec.aliases)
        print(f"{spec.resource}  ({aliases:<20}) {spec.description}")


def _fuse_negative_values(argv: list[str]) -> list[str]:
    """`--vol -4,2,...` (space form) reads as `--vol` with no value to argparse,
    since it only recognizes a following token as a value when it doesn't look
    like another option -- and a leading '-' makes it look like one. None of
    this parser's flags start with a digit, so `--vol`/`--patch` followed by a
    token matching -digit... is unambiguously that flag's value; fuse it into
    the `--vol=...` form argparse already handles correctly.
    """
    fused = []
    i = 0
    while i < len(argv):
        tok = argv[i]
        if tok in ("--vol", "--patch") and i + 1 < len(argv) and re.match(r"^-\d", argv[i + 1]):
            fused.append(f"{tok}={argv[i + 1]}")
            i += 2
            continue
        fused.append(tok)
        i += 1
    return fused


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--track", help="track alias/resource id, or 'all' (e.g. boss, level1, Level_01)")
    parser.add_argument("--seed", type=int, help="RNG seed, for reproducing a specific roll (only valid with a single --track)")
    parser.add_argument("--out-dir", default=str(DEFAULT_OUT_DIR), help=f"output directory (default: {DEFAULT_OUT_DIR})")
    parser.add_argument("--export-vgm", action="store_true",
                         help="also render straight to VGM via Furnace's headless exporter "
                              f"(default destination: {DEFAULT_VGM_OUT_DIR}/<resource>.vgm, e.g. Boss.vgm, "
                              "overwriting the existing file)")
    parser.add_argument("--vgm-out-dir", default=str(DEFAULT_VGM_OUT_DIR),
                         help=f"VGM output directory, only used with --export-vgm (default: {DEFAULT_VGM_OUT_DIR})")
    parser.add_argument("--vol", help=f"{len(ROLE_ORDER)} comma-separated integer volume offsets, "
                                       f"{','.join(ROLE_ORDER)} order (only valid with a single --track)")
    parser.add_argument("--patch", help=f"{len(ROLE_ORDER)} comma-separated hex instrument indices (00-FF), "
                                         f"{','.join(ROLE_ORDER)} order (only valid with a single --track)")
    style_choices = ", ".join(f"{k}={v}" for k, v in sorted(compose.STYLE_NAMES.items()))
    parser.add_argument("--style", type=int, default=compose.STYLE_KRAFTWERK,
                         help=f"composition style: {style_choices} (default: {compose.STYLE_KRAFTWERK})")
    parser.add_argument("--list", action="store_true", help="list all tracks and exit")
    parser.add_argument("--prog", help="styles 9 and up: A,B chord progression indices for the two themes "
                                        "(see --list-progs); the rest of the seed's composition is unchanged")
    parser.add_argument("--list-progs", action="store_true",
                        help="list the chord progression banks of --style (or of every style 9 and up) and exit")
    parser.add_argument("--bpm", type=float, help="override the track's tempo (ticks per row are whole numbers at "
                                                  "60 Hz, so 4/4 lands on 900/n: 180, 150, 128.6, 112.5, 100 ...)")
    parser.add_argument("--scratch", action="store_true",
                        help=f"write to {SCRATCH_DIR} instead (both .fur and .vgm) and leave the manifest alone, "
                             "for trying things out")
    parser.add_argument("--from-manifest", action="store_true",
                         help=f"rebuild --track (or 'all') from the seed/style/vol/patch recorded in {MANIFEST.name}; "
                              "--vol/--patch given here still override the recorded ones")
    args = parser.parse_args(_fuse_negative_values(sys.argv[1:]))

    if args.list:
        cmd_list()
        return 0
    if args.list_progs:
        from musicgen import silvergun
        given = "--style" in sys.argv or any(a.startswith("--style=") for a in sys.argv)
        styles = [args.style] if given else [k for k in sorted(compose.STYLE_NAMES) if compose.style_kit(k)]
        for st in styles:
            kit = compose.style_kit(st)
            if kit is None:
                parser.error(f"style {st} has no progression bank (only styles 9 and up do)")
            majb, minb = (kit.MAJOR_BANK, kit.MINOR_BANK) if kit is silvergun else (kit.major_bank, kit.minor_bank)
            print(f"style {st} ({compose.STYLE_NAMES[st]})")
            for label, bank in (("major", majb), ("minor", minb)):
                print(f"  {label} (tracks whose scale is {label}):")
                for i, (tier, p) in enumerate(bank):
                    print(f"    {i:2d}  tier {tier}  {silvergun.describe(p)}")
        return 0
    if args.scratch:
        args.out_dir = args.vgm_out_dir = str(SCRATCH_DIR)
    prog = None
    if args.prog:
        prog = tuple(int(x) for x in args.prog.split(","))
        if len(prog) != 2:
            parser.error("--prog takes two indices, A,B")

    if args.from_manifest:
        manifest = _load_manifest()
        names = [s.resource for s in tracks.TRACKS] if (args.track or "").lower() == "all" else [tracks.resolve(args.track).resource]
        bank = load_bank()
        for name in names:
            if name not in manifest:
                parser.error(f"{name} is not in {MANIFEST}")
            e = manifest[name]
            vol = _parse_vol(args.vol) if args.vol else _parse_vol(e["vol"])
            patch = _parse_patch(args.patch) if args.patch else _parse_patch(e["patch"])
            p = prog or (tuple(int(x) for x in e["prog"].split(",")) if e.get("prog") else None)
            generate_one(_with_bpm(tracks.resolve(name), args.bpm or e.get("bpm")), e["seed"], bank,
                         Path(args.out_dir), export_vgm=args.export_vgm, vgm_out_dir=Path(args.vgm_out_dir),
                         vol_overrides=vol, patch_overrides=patch, style=e["style"], prog=p, record=not args.scratch)
        return 0

    if args.style not in compose.STYLE_NAMES:
        parser.error(f"--style must be one of {style_choices}, got {args.style}")

    if not args.track:
        parser.error("--track is required (or use --list)")

    out_dir = Path(args.out_dir)
    vgm_out_dir = Path(args.vgm_out_dir)

    if args.track.lower() == "all":
        if args.seed is not None:
            parser.error("--seed only makes sense with a single --track, not --track all")
        if args.vol or args.patch:
            parser.error("--vol/--patch only make sense with a single --track, not --track all")
        bank = load_bank()
        for spec in tracks.TRACKS:
            generate_one(_with_bpm(spec, args.bpm), random.randrange(2**31), bank, out_dir,
                         export_vgm=args.export_vgm, vgm_out_dir=vgm_out_dir, style=args.style,
                         record=not args.scratch)
        return 0

    try:
        spec = tracks.resolve(args.track)
    except KeyError as e:
        parser.error(str(e))
        return 2

    try:
        vol_overrides = _parse_vol(args.vol) if args.vol else None
        patch_overrides = _parse_patch(args.patch) if args.patch else None
    except ValueError as e:
        parser.error(str(e))
        return 2

    seed = args.seed if args.seed is not None else random.randrange(2**31)
    bank = load_bank()
    generate_one(_with_bpm(spec, args.bpm), seed, bank, out_dir, export_vgm=args.export_vgm, vgm_out_dir=vgm_out_dir,
                 vol_overrides=vol_overrides, patch_overrides=patch_overrides, style=args.style, prog=prog,
                 record=not args.scratch)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
