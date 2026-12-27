#!/usr/bin/env python3
"""Replay the reference's recorded sessions through the Mac renderer and compare everything it kept.

  compare.py OUT [--session NAME] [--look browser|sharp] [--motion]

OUT is the kit's output folder. State and sound must match exactly. Pictures are measured against the
full-resolution build of the same source (`sharp`) and against the browser screenshots, which end below the
status icons. With --look sharp the rows under the icons are measured against the same original drawn taller (tall.c)."""
import argparse
import concurrent.futures
import json
import os
from pathlib import Path
import struct
import subprocess as sp
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
from prepare import REFERENCE

ICONS = 72  # rows of the status icons
KEYS = {"Space": 1, "Escape": 2, "KeyM": 3, "KeyR": 4, "KeyN": 5, "KeyH": 6}
HELD = {"KeyD": 0, "ArrowRight": 0, "KeyA": 1, "ArrowLeft": 1, "KeyW": 2, "ArrowUp": 2, "KeyS": 3, "ArrowDown": 3, "KeyC": 4, "ShiftLeft": 5, "ShiftRight": 5}
RENDERED = {"cam.0", "cam.1", "cam.2", "F", "mid", "hor"}  # written while drawing, not while playing


def symbols():
    out = {}
    for line in (REFERENCE / "build/map.txt").read_text().splitlines():
        w = line.split()
        if len(w) == 4:
            try:
                out[w[3]] = int(w[0], 16), int(w[2], 16)
            except ValueError:
                pass
    return out


def session(name, path, shots, look):
    """Inputs, the frames the browser painted and its own state words, as one stream of 32-bit words for test.c."""
    sym = symbols()
    data = json.loads((REFERENCE / f"harness/input/{name}.json").read_text())
    lines = (REFERENCE / f"capture/run1/{name}/state.jsonl").read_text().splitlines()
    head, rows = json.loads(lines[0]), [json.loads(x) for x in lines[1:]]
    fields = [(sym[n][0] + 4 * i, 1 if t == "b" else 4, 2 if n.startswith("strikeDir") else n in RENDERED) for n, t, *c in head["fields"] for i in range(c[0] if c else 1)]
    blocks = [sym[n] for n in head["blocks"]]
    words = [len(rows), len(fields), len(blocks), len(shots), *(int(x) for f in fields for x in f), *(x for b in blocks for x in b), *shots]
    events, kept = {}, set(shots)
    for e in data["events"]:
        events.setdefault(e["frame"], []).append(e)
    real = lambda v: struct.unpack("<I", struct.pack("<f", v))[0]
    for i, row in enumerate(rows):
        now = events.get(i + 1, [])
        # The full-resolution build also painted every frame it kept; the browser's picture can be one frame old.
        words += [int(bool(row["p"]) or (look == "sharp" and i + 1 in kept)), len(now)]
        for e in now:
            if "code" in e:
                words += [4 if e["type"] == "keydown" else 5, KEYS.get(e["code"], 0), HELD.get(e["code"], 15), 0]
            else:
                words += [dict(down=1, move=2, up=3)[e["type"]], e["id"], real(e["x"] * 2), real(e["y"] * 2)]
        s = row["s"]
        words += [int(s[k:k + 8], 16) for k in range(0, len(s), 8)]
        for b in row["b"]:
            words += [int(b[:8], 16), int(b[8:], 16)] if b else [0, 0]
    path.write_bytes(struct.pack(f"<{len(words)}I", *words))


def picture(path):
    return np.asarray(Image.open(path).convert("RGB"), dtype=np.float32)


def blur(a):
    """A 3 x 3 mean: forgives a one-pixel shift, not a missing or wrong shape."""
    p = np.pad(a, ((1, 1), (1, 1), (0, 0)), mode="edge")
    return sum(p[1 + y:p.shape[0] - 1 + y, 1 + x:p.shape[1] - 1 + x] for y in (-1, 0, 1) for x in (-1, 0, 1)) / 9


def measure(ours, theirs):
    d = np.abs(ours - theirs).max(axis=2)
    return dict(mean=float(np.abs(ours - theirs).mean()), over24=float((d > 24).mean() * 100), soft=float(np.abs(blur(ours) - blur(theirs)).mean()))


def main():
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    cli.add_argument("out", type=Path)
    cli.add_argument("--session", action="append")
    cli.add_argument("--look", choices=["browser", "sharp"], default="browser")
    cli.add_argument("--motion", action="store_true", help="also every frame of the two motion sequences")
    args = cli.parse_args()
    shots, table = json.loads((REFERENCE / "harness/shots.json").read_text()), {}
    folder = args.out / f"compare-{args.look}"
    sp.run([args.out / "run", "touch"], check=True)
    env = dict(os.environ, SANDWAKE_LOOK=args.look, **({"SANDWAKE_TALL": "1"} if args.look == "sharp" else {}))

    def play(name):
        want = {int(f): f"{int(f):05d}-{label}" for f, label in shots[name]["shots"].items()}
        moving = {f: f"{label}/{f:05d}" for label, (a, b) in shots[name]["sequences"].items() for f in range(a, b + 1)} if args.motion else {}
        frames = sorted({*want, *moving})
        here = folder / name
        for f in frames:
            (here / {**want, **moving}[f]).parent.mkdir(parents=True, exist_ok=True)
        session(name, here / "session.bin", frames, args.look)
        done = sp.run([args.out / "run", here / "session.bin", here], capture_output=True, text=True, env=env)
        print(f"{name}: {done.stdout.strip()} {done.stderr.strip()}", flush=True)
        audio = (REFERENCE / f"capture/run1/{name}/audio.wav").read_bytes()[44:]
        ours = (here / "audio.pcm").read_bytes()
        rows = {"sound": len(audio) == len(ours) and audio == ours, "ok": done.returncode == 0}

        def one(f):
            out = {}
            raw, tall = here / f"{f:05d}.ppm", here / f"{f:05d}.tall.ppm"
            original = picture(tall) if tall.exists() else None
            for label in {want.get(f), moving.get(f)} - {None}:
                Image.open(raw).save(here / f"{label}.png")
                mine = picture(raw)
                if original is not None:
                    Image.open(tall).save(here / f"{label}.tall.png")
                    out[f"icons:{label}"] = measure(mine[:ICONS], original[:ICONS])
                    out[f"original:{label}"] = measure(original[ICONS:], picture(REFERENCE / f"capture/fullres/{name}/{label}.png"))
                for kind, root in (("sharp", "fullres"), ("browser", "run1")):
                    out[f"{kind}:{label}"] = measure(mine[ICONS:], picture(REFERENCE / f"capture/{root}/{name}/{label}.png"))
            raw.unlink()
            tall.unlink(missing_ok=True)
            return out

        with concurrent.futures.ThreadPoolExecutor(3) as pool:
            for part in pool.map(one, frames):
                rows.update(part)
        return name, rows

    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        for name, rows in pool.map(play, args.session or ["crossing", "loss", "thrown"]):
            table[name] = rows
    old = folder / "report.json"
    table = {**(json.loads(old.read_text()) if old.exists() else {}), **table}
    old.write_text(json.dumps(table, indent=1))
    for name, rows in table.items():
        print(f"{name}: state {'exact' if rows['ok'] else 'DIFFERS'}, sound {'exact' if rows['sound'] else 'DIFFERS'}")
        for kind, what in (("sharp", "below the icons, full resolution"), ("browser", "below the icons, browser"), ("icons", "under the icons, taller original"), ("original", "taller original itself, below the icons")):
            part = [(v, k) for k, v in rows.items() if k.startswith(kind + ":") and "/" not in k]
            part = part if kind == args.look or kind != "browser" else []
            if part:
                print(f"  -- {what}")
            for v, k in part:
                print(f"  {k:44s} mean {v['mean']:5.2f}  over24 {v['over24']:5.2f}%  soft {v['soft']:5.2f}")

    if not all(table[n]["ok"] and table[n]["sound"] for n in args.session or ["crossing", "loss", "thrown"]):
        raise SystemExit(1)


if __name__ == "__main__":
    main()
