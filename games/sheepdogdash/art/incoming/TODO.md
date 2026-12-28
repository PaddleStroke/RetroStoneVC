# Sheepdog Dash art TODO

> **Code-drawn art, no image generation.** Every sprite, tile and panorama of Sheepdog Dash is drawn by
> `games/sheepdogdash/tools/make_art.py` with the 8BCraft house style kit (`games/common/tools/house_style.py`,
> rules in `docs/art-direction.md`). Image agents: there is nothing to generate here. Do not add AI
> images to this folder.

To change the art: edit `tools/make_art.py`, run `make sheepdogdash-art` (it rewrites `art/`), look at the
game (`make sheepdogdash-screenshots`), commit `art/` with the script.

## Checklist (house style)
- [x] 1-px outline on every sprite (the material's darkest shade towards violet or navy; UI: #161228)
- [x] 3-4 shades per material, light from the top-left
- [x] the hero reads at 1x on the busiest background; 4 frames a run, its scarf always red
- [x] players 2-4: the dog with a blue, green, pink scarf (the house kit's palettes)
- [x] backgrounds: lower contrast than the playfield, no outline on the far layer
- [x] the title logo colours: two ramps in src/draw.c (title_ramps)
