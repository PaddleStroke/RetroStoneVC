# Weasel, Again art TODO

> **Code-drawn art, no image generation.** Every sprite, tile and panorama of Weasel, Again is drawn by
> `games/weaselagain/tools/make_art.py` with the 8BCraft house style kit (`games/common/tools/house_style.py`,
> rules in `docs/art-direction.md`). Image agents: there is nothing to generate here. Do not add AI
> images to this folder.

To change the art: edit `tools/make_art.py`, run `make weaselagain-art` (it rewrites `art/`), look at the
game (`make weaselagain-screenshots`), commit `art/` with the script.

## Checklist (house style)
- [x] 1-px outline on every sprite (the material's darkest shade towards violet or navy; UI: #161228)
- [x] 3-4 shades per material, light from the top-left
- [x] the weasel reads at 1x on all six floors; stretched and gathered in its gallop
- [x] the past selves = the weasel's palette washed by the moon, a scarf each (build_assets.py SCARVES, MOON), never mistaken for the live one
- [x] backgrounds: lower contrast than the playfield, no outline on the far layer
- [x] the title logo colours: two ramps in src/draw.c (title_ramps)
