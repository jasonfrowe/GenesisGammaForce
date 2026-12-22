#!/usr/bin/env python3
"""MegaGammaForce's sound effects as PCM for XGM2.

MegaGammaForce plays its effects as OPL2 register streams (its gtools/gen_sfx.py writes them to
music/sfx/<name>.vgm). The Genesis has no OPL2, and XGM2 plays effects as samples, so this renders
each stream through Nuked OPL2 Lite (gtools/opl2render), the sound MGF makes, and writes
res/sfx/<name>.wav: mono, 8-bit range, at XGM2's 13300 Hz. res/resources.res lists them (rescomp
WAV, XGM2).

Each effect is trimmed where it falls below the floor, faded out, and capped at MAX_SECONDS
(some releases ring for seconds; on one PCM channel they would block the next effect). One gain
for all keeps MGF's balance between them.

Usage: .venv/bin/python gtools/generate_sfx.py [--mgf ../../rp6502/MegaGammaForce]
"""

import argparse
import subprocess
import wave
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parent.parent
RENDER_RATE = 44100
OUT_RATE = 13300
GAIN = 4.8          # MGF's effects peak near 4000-7000 of 32767: the loudest reaches full scale
FLOOR = 0.02        # trim once below this fraction of full scale
FADE = 0.04         # seconds of fade at the end
MAX_SECONDS = {"big_explode": 1.6, "player_die": 1.6, "hyper": 1.4, "clear": 2.0, "extend": 1.6}
DEFAULT_MAX = 1.2

# MGF's order (its gen/sfx_ids.h), which src/sfx.h keeps.
NAMES = ["vulcan", "homing", "spread", "plasma", "sword", "hyper", "player_die", "chain", "absorb",
         "clear", "lock", "extend", "levelup", "enemy_fire", "explode", "big_explode", "warning",
         "boss_hit"]


def hiss():
    """Not MGF's: AtariGammaForce's rocket on its rail (stage 7), noise rising to the launch, 0.8 s."""
    n = int(0.8 * OUT_RATE)
    noise = np.random.default_rng(7).uniform(-1, 1, n)
    out, low, band = np.zeros(n), 0.0, 0.0
    for i in range(n):  # a band-pass sweeping from 500 to 3500 Hz
        k = i / n
        f = 2 * np.sin(np.pi * (500 + 3000 * k * k) / OUT_RATE)
        low += f * band
        band += f * (noise[i] - low - 0.5 * band)
        out[i] = band * (0.25 + 0.75 * k)
    return out / np.max(np.abs(out)) * 0.7


def blip():
    """Not MGF's: the cutscenes' teletype (cutscene.c), a 1.6 kHz tick with a quick fall, 19 ms."""
    n = 256
    t = np.arange(n) / OUT_RATE
    tone = np.sign(np.sin(2 * np.pi * 1600 * t)) * 0.6 + np.sin(2 * np.pi * 3200 * t) * 0.2
    return lowpass(tone * np.exp(-t * 180), OUT_RATE, 4000) * 0.5


def write(path, x):
    pcm = np.round(x * 127).astype(np.int16) * 256  # the 8-bit levels XGM2 will play
    with wave.open(str(path), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(OUT_RATE)
        w.writeframes(pcm.astype("<i2").tobytes())


def build_renderer():
    src = ROOT / "gtools" / "opl2render"
    exe = ROOT / "out" / "opl2render"
    exe.parent.mkdir(exist_ok=True)
    subprocess.run(["cc", "-O2", "-o", str(exe), str(src / "render.c"), str(src / "opl2.c")], check=True)
    return exe


def lowpass(x, rate, cutoff):
    """A windowed-sinc low-pass, so resampling down to OUT_RATE doesn't alias."""
    n = 127
    t = np.arange(n) - (n - 1) / 2
    h = np.sinc(2 * cutoff / rate * t) * np.blackman(n)
    return np.convolve(x, h / h.sum(), mode="same")


def resample(x, rate, out_rate):
    x = lowpass(x, rate, out_rate * 0.45)
    pos = np.arange(int(len(x) * out_rate / rate)) * (rate / out_rate)
    return np.interp(pos, np.arange(len(x)), x)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--mgf", default=str(ROOT.parent.parent / "rp6502" / "MegaGammaForce"))
    args = ap.parse_args()
    exe = build_renderer()
    out_dir = ROOT / "res" / "sfx"
    out_dir.mkdir(parents=True, exist_ok=True)
    tmp = ROOT / "out" / "sfx_render.wav"
    total = 0
    for name in NAMES:
        src = Path(args.mgf) / "music" / "sfx" / f"{name}.vgm"
        cap = MAX_SECONDS.get(name, DEFAULT_MAX)
        subprocess.run([str(exe), str(src), str(tmp), str(RENDER_RATE), str(cap + 0.5)], check=True,
                       stdout=subprocess.DEVNULL)
        with wave.open(str(tmp)) as w:
            x = np.frombuffer(w.readframes(w.getnframes()), dtype="<i2").astype(np.float64) / 32768
        x = resample(x * GAIN, RENDER_RATE, OUT_RATE)
        loud = np.nonzero(np.abs(x) > FLOOR)[0]
        end = min(int(cap * OUT_RATE), (loud[-1] + 1) if len(loud) else 1)
        x = x[:end]
        fade = min(end, int(FADE * OUT_RATE))
        x[end - fade:] *= np.linspace(1, 0, fade)
        clipped = int(np.sum(np.abs(x) > 1))
        x = np.clip(x, -1, 1)
        write(out_dir / f"{name}.wav", x)
        total += (end + 255) // 256 * 256
        print(f"  {name:12} {end / OUT_RATE:5.2f}s  peak {np.max(np.abs(x)):.2f}" +
              (f"  clipped {clipped}" if clipped else ""))
    write(out_dir / "hiss.wav", hiss())
    write(out_dir / "blip.wav", blip())
    tmp.unlink()
    print(f"{len(NAMES)} effects, {total // 1024} KB in ROM")


if __name__ == "__main__":
    main()
