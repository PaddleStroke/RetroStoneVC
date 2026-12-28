# Gibbon Gongs art TODO

> **Code-drawn art, no image generation.** Every sprite, tile and panorama of Gibbon Gongs is drawn by
> `games/towertoss/tools/make_art.py` with the 8BCraft house style kit (`games/common/tools/house_style.py`,
> rules in `docs/art-direction.md`). Image agents: there is nothing to generate here. Do not add AI
> images to this folder.

To change the art: edit `tools/make_art.py`, run `make towertoss-art` (it rewrites `art/`), look at the
game (`make towertoss-screenshots`), commit `art/` with the script.

## Checklist (house style)
- [ ] 1-px outline on every sprite (the material's darkest shade towards violet or navy; UI: #161228)
- [ ] 3-4 shades per material, light from the top-left
- [ ] the gibbon reads at 1x by night and by day; its arms are beads (src/draw.c), its body and faces are sprites
- [ ] a gong asleep and one awake cannot be confused: bronze with shut eyes, gold with open ones
- [ ] the boxes are drawn by src/canvas.c: their colours are the canvas palette's (tools/build_assets.py)
- [ ] backgrounds: lower contrast than the playfield, no outline on the far layer
- [ ] the title logo colours: two ramps in src/draw.c (title_ramps)
