# Ibex Ski Jump art TODO

> **Code-drawn art, no image generation.** Every sprite, tile and panorama of Ibex Ski Jump is drawn by
> `games/ibexjump/tools/make_art.py` with the 8BCraft house style kit (`games/common/tools/house_style.py`,
> rules in `docs/art-direction.md`). Image agents: there is nothing to generate here. Do not add AI
> images to this folder.

To change the art: edit `tools/make_art.py`, run `make ibexjump-art` (it rewrites `art/`), look at the
game (`make ibexjump-screenshots`), commit `art/` with the script.

## Checklist (house style)
- [x] 1-px outline on every sprite (the material's darkest shade towards violet or navy; UI: #161228)
- [x] 3-4 shades per material, light from the top-left
- [x] the hero reads at 1x on every hill, by day and by night; its angle in the air reads at a glance
- [x] players 2-4 = the hero's suit in another colour (build_assets.py SUIT_HUES, P2_HUE)
- [x] backgrounds: lower contrast than the playfield, no outline on the far layer
- [x] the title logo colours: two ramps in src/draw.c (title_ramps)
