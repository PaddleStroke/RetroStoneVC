#!/usr/bin/env python3
"""Tapir Trail: a whole level as the game draws it, for looking a level over: the headless runner's pictures put side by side.

    panorama.py LEVEL (1-1 ..) OUT.png [--from COLUMN] [--columns N] [--scale 0.5] [--frames 3] [--opt key=value ...]

It reads the level's file as it is now (--data): no build after a change. Run from the repository's root after make tapirtrail. MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tapirtrail/LICENSE.
"""
import argparse
import os
import subprocess
import sys
import tempfile

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import level_view  # noqa: E402

ap = argparse.ArgumentParser()
ap.add_argument("level")
ap.add_argument("out")
ap.add_argument("--from", dest="x0", type=int, default=0)
ap.add_argument("--columns", type=int, default=999)
ap.add_argument("--scale", type=float, default=0.5)
ap.add_argument("--frames", type=int, default=3)
ap.add_argument("--opt", action="append", default=[])
a = ap.parse_args()
g = level_view.rows(os.path.join(HERE, "..", "levels", a.level + ".txt"))
w, h = min(len(g[0]) - a.x0, a.columns), len(g)
world, n = (int(v) for v in a.level.split("-"))
out = Image.new("RGB", (w * 16, h * 16))
with tempfile.TemporaryDirectory() as t:
    p = os.path.join(t, "p.png")
    for y in range(0, max(1, h - 1), 15):
        y = min(y, max(0, h - 15))
        for x in range(0, w, 34):
            x1 = max(1, min(a.x0 + x, len(g[0]) - 35))         # (0: no look)
            cmd = ["./build/host/tapirtrail_headless", "--frames", str(a.frames), "--width", "560", "--png", p, "--data", os.path.join(HERE, ".."), "--opt", "ready=1", "--opt", "music=0",
                   "--opt", "level=%d" % ((world - 1) * 6 + n), "--opt", "look=%d" % x1, "--opt", "looky=%d" % y]
            for o in a.opt:
                cmd += ["--opt", o]
            subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=True)
            im = Image.open(p).convert("RGB")
            top = 0 if y == 0 else 40                           # (the petals and drops at the top of the screen)
            out.paste(im.crop((0, top, im.width, 240)), ((x1 - a.x0) * 16, y * 16 + top))
out.resize((int(out.width * a.scale), int(out.height * a.scale)), Image.LANCZOS).save(a.out)
