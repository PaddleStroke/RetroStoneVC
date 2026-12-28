"""Wingcase: the notebook's letters, a proportional pixel font: the house font's capitals, digits and signs (sdk/tools/gen_font.py) trimmed
to their width, and small letters drawn here: 9 rows (0-6 above the line, 7-8 below it), x-height rows 2-6.
glyphs() -> {char: (width, [9 rows of '#'/' '])}. A translation adds its accented letters here (docs/i18n.md: the rest is UTF-8 ready).
MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "..", "sdk", "tools"))
from gen_font import G as HOUSE  # noqa: E402

LOWER = {
    "a": ["", "", " ## ", "   #", " ###", "#  #", " ###"],
    "b": ["#", "#", "### ", "#  #", "#  #", "#  #", "### "],
    "c": ["", "", " ##", "#  ", "#  ", "#  ", " ##"],
    "d": ["   #", "   #", " ###", "#  #", "#  #", "#  #", " ###"],
    "e": ["", "", " ## ", "#  #", "####", "#   ", " ###"],
    "f": [" ##", "#  ", "###", "#  ", "#  ", "#  ", "#  "],
    "g": ["", "", " ###", "#  #", "#  #", "#  #", " ###", "   #", " ## "],
    "h": ["#   ", "#   ", "### ", "#  #", "#  #", "#  #", "#  #"],
    "i": ["#", "", "#", "#", "#", "#", "#"],
    "j": [" #", "", " #", " #", " #", " #", " #", " #", "# "],
    "k": ["#   ", "#   ", "#  #", "# # ", "##  ", "# # ", "#  #"],
    "l": ["# ", "# ", "# ", "# ", "# ", "# ", " #"],
    "m": ["", "", "## # ", "# # #", "# # #", "# # #", "# # #"],
    "n": ["", "", "### ", "#  #", "#  #", "#  #", "#  #"],
    "o": ["", "", " ## ", "#  #", "#  #", "#  #", " ## "],
    "p": ["", "", "### ", "#  #", "#  #", "#  #", "### ", "#   ", "#   "],
    "q": ["", "", " ###", "#  #", "#  #", "#  #", " ###", "   #", "   #"],
    "r": ["", "", "# #", "## ", "#  ", "#  ", "#  "],
    "s": ["", "", " ###", "#   ", " ## ", "   #", "### "],
    "t": ["#  ", "#  ", "###", "#  ", "#  ", "#  ", " ##"],
    "u": ["", "", "#  #", "#  #", "#  #", "#  #", " ###"],
    "v": ["", "", "#   #", "#   #", " # # ", " # # ", "  #  "],
    "w": ["", "", "# # #", "# # #", "# # #", "# # #", " # # "],
    "x": ["", "", "#  #", "#  #", " ## ", "#  #", "#  #"],
    "y": ["", "", "#  #", "#  #", "#  #", "#  #", " ###", "   #", " ## "],
    "z": ["", "", "####", "   #", " ## ", "#   ", "####"],
    ".": ["", "", "", "", "", "", "#"],
    ",": ["", "", "", "", "", "", " #", " #", "# "],
    ":": ["", "", "", "#", "", "", "#"],
    ";": ["", "", "", " #", "", "", " #", " #", "# "],
    "'": ["#", "#"],
    "!": ["#", "#", "#", "#", "#", "", "#"],
    "I": ["###", " # ", " # ", " # ", " # ", " # ", "###"],
    "(": [" #", "# ", "# ", "# ", "# ", "# ", " #"],
    ")": ["# ", " #", " #", " #", " #", " #", "# "],
    "-": ["", "", "", "", "###"],
}


def glyphs():
    out = {" ": (3, [""] * 9)}
    for c, rows in list(HOUSE.items()) + list(LOWER.items()):
        if len(c) != 1 or not 32 < ord(c) < 127:
            continue
        rows = [r.rstrip() for r in rows] + [""] * (9 - len(rows))
        used = [r for r in rows if r.strip()]
        if not used:
            continue
        left = min(len(r) - len(r.lstrip()) for r in used)
        rows = [r[left:] for r in rows]
        w = max(len(r) for r in rows)
        out[c] = (w, [r.ljust(w) for r in rows])
    for k in "1":                                                       # digits keep one width: columns of numbers line up
        w, rows = out[k]
        out[k] = (5, [(" " + r).ljust(5) for r in rows])
    return out
