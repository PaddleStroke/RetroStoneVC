#!/usr/bin/env python3
"""The game-over panel on a phone held upright (house_tall.h): sliding in and at rest, one banner and one whole panel in
the picture, never a second copy of a part of it.

    panel_once.py <headless binary> <out dir> <runner options of a run that ends>

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): LICENSE-MIT.
"""
import os
import re
import subprocess
import sys

from PIL import Image

NAVY = (41, 65, 115)        # the house panel's fill, as the console shows it
PHONE = ["--display", "1080x2340", "--visible", "--opt", "music=0"]
AFTER = (5, 9, 13, 60)      # frames after the panel's start: the last one at rest


def heights(path):
    """the heights of the banner and of the panel, down a column left of the panel's texts"""
    im = Image.open(path).convert("RGB")
    x, out, n = im.width * 22 // 100, [], 0
    for y in range(im.height + 1):
        if y < im.height and im.getpixel((x, y)) == NAVY:
            n += 1
        else:
            if n > 3:
                out.append(n)
            n = 0
    return out


def main():
    headless, out, opts = sys.argv[1], os.path.join(sys.argv[2], "panel-once"), sys.argv[3:]
    os.makedirs(out, exist_ok=True)
    env = {k: v for k, v in os.environ.items() if k != "RS_WIDTH"}

    def start(frames, *more):
        return subprocess.Popen([headless, *PHONE, "--frames", str(frames), *opts, *more], env=env,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")

    m = None
    with start(20000) as p:
        for line in p.stdout:
            m = re.search(r"run 1 over at frame (\d+)", line)
            if m:
                p.kill()
                break
    if not m:
        print("  FAIL the panel on an upright phone: the run did not end")
        return 1
    over = int(m.group(1))
    pics = [os.path.join(out, "%s-%d.png" % (os.path.basename(headless), d)) for d in AFTER]
    start(over + AFTER[-1] + 1, *[a for d, p in zip(AFTER, pics) for a in ("--shot", "%d:%s" % (over + d, p))]).communicate()
    h = [heights(p) for p in pics]
    good = len(h[-1]) >= 1 and all(k == h[-1] for k in h)
    print("  %s the panel on an upright phone slides in whole, once: %s" % ("ok  " if good else "FAIL", h))
    return 0 if good else 1


if __name__ == "__main__":
    sys.exit(main())
