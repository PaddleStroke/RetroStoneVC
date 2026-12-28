"""Turns a save of Crumb Parade into a sound one of version 1 (main.c save_sum), for smoke_test.sh.
MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/antparade/LICENSE."""
import sys

b = bytearray(open(sys.argv[1], "rb").read())
b[4], s = 1, 0x5153
for v in b[:24]:
    s = (s * 31 + v) & 0xffff
b[24:26] = s.to_bytes(2, "little")
open(sys.argv[1], "wb").write(b)
