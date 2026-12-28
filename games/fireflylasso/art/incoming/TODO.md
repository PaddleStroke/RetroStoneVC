# Firefly Lasso art TODO

> **Code-drawn art, no image generation.** Every sprite, tile and panorama of Firefly Lasso is drawn by
> `games/fireflylasso/tools/make_art.py` with the 8BCraft house style kit (`games/common/tools/house_style.py`,
> rules in `docs/art-direction.md`). Image agents: there is nothing to generate here. Do not add AI
> images to this folder.

To change the art: edit `tools/make_art.py`, run `make fireflylasso-art` (it rewrites `art/`), look at the
game (`make fireflylasso-screenshots`), commit `art/` with the script.

## Checklist (house style)
- [x] 1-px outline on every sprite (the material's darkest shade towards violet or navy; UI: #161228)
- [x] 3-4 shades per material, light from the top-left
- [x] the hero reads at 1x on the busiest background; 2 beats of the wings at 5 slopes, its hat always red
- [x] player 2: a blue hat (the house kit's hues)
- [x] backgrounds: lower contrast than the playfield, no outline on the far layer
- [x] light (fireflies, halos, sparks) without an outline: its colours are added to the night
- [x] the title logo colours: two ramps in src/draw.c (title_ramps)
