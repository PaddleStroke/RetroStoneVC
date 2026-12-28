/*
 * The kit's stick and button (games/common/src/house_touch.h) alone: scripted fingers, no console behind them.
 *     sh games/common/tests/touch_kit_test.sh [out dir]
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): LICENSE-MIT.
 */
#include <stdio.h>
#include <string.h>
#include "house_touch.h"

/* ---- the console, as far as the header asks for it ---- */
static rs_touch_point F[RS_TOUCH_MAX];
static uint8_t busy[RS_TOUCH_MAX];
static int ox, oy, vx0, vx1 = 320, bottom = 240, tiles, sprites;
static struct { int x, y, tile, flags; } spr[16];
static uint8_t pic[HU_TOUCH_TILES][64];
static rs_color blue;
static hu_config cfg = {.obj_vram = 1000, .obj_pal = 3};
const rs_touch_point *rs_touch(int i) { return i >= 0 && i < RS_TOUCH_MAX && busy[i] ? &F[i] : NULL; }
int rs_screen_origin_x(void) { return ox; }
int rs_screen_origin_y(void) { return oy; }
int rs_screen_visible_x0(void) { return vx0; }
int rs_screen_visible_x1(void) { return vx1; }
int rs_screen_bottom(void) { return bottom; }
const hu_config *hu_cfg(void) { return &cfg; }
void rs_pal_set(int i, rs_color c) { if (i == RS_PAL_OBJ(3) + 15) blue = c; }
void rs_tiles_load8(int first, const uint8_t *px, int n)
{
    if (n == 1 && first >= 1200 && first < 1200 + HU_TOUCH_TILES) memcpy(pic[first - 1200], px, 64), tiles++;
}
int rs_spr(int x, int y, int tile, int w, int h, int pal, int prio, int flags)
{
    (void)w, (void)h, (void)pal, (void)prio;
    if (sprites < 16) spr[sprites].x = x, spr[sprites].y = y, spr[sprites].tile = tile, spr[sprites].flags = flags;
    return sprites++;
}

/* ---- the fingers: put down, moved, lifted; frame() ages them ---- */
static void down(int i, int x, int y)
{
    memset(&F[i], 0, sizeof F[i]);
    F[i].x = F[i].x0 = (int16_t)x, F[i].y = F[i].y0 = (int16_t)y;
    F[i].down = F[i].pressed = busy[i] = 1;
}
static void move(int i, int x, int y) { F[i].x = (int16_t)x, F[i].y = (int16_t)y; }
static void up(int i) { F[i].down = F[i].pressed = 0, F[i].released = 1; }

static struct { hu_stick stick; hu_button a, b; } T;
static int hit_a, hit_b, wide;
static void frame(void)
{
    unsigned taken = 0;
    hu_button_corner(&T.a, HU_BUTTON_DX, HU_BUTTON_DY);
    hu_button_corner(&T.b, HU_BUTTON_DX + 48, HU_BUTTON_DY);
    hit_b = hu_button_update(&T.b, 0, &taken);
    hit_a = hu_button_update(&T.a, wide, &taken);
    hu_stick_update(&T.stick, hu_touch_left(), hu_touch_mid(), &taken);
    for (int i = 0; i < RS_TOUCH_MAX; i++) {
        F[i].pressed = 0;
        if (F[i].released) F[i].released = busy[i] = 0;
    }
}

static int fail, count;
static void check(int good, const char *what)
{
    count++;
    printf("  %s %s\n", good ? "ok  " : "FAIL", what);
    fail |= !good;
}

int main(void)
{
    int dx, dy, k;
    /* the stick */
    frame();
    check(!T.stick.finger && !hu_stick_vec(&T.stick, &dx, &dy) && !dx && !dy, "no finger: no stick, no speed");
    down(0, 70, 150), frame();
    check(T.stick.finger == 1 && T.stick.x0 == 70 && T.stick.y0 == 150, "the stick is where the finger goes down");
    move(0, 73, 150), frame();
    check(hu_stick_vec(&T.stick, &dx, &dy) == 0 && !dx, "3 px: the dead zone");
    move(0, 83, 150), frame(), k = hu_stick_vec(&T.stick, &dx, &dy);
    check(k > 90 && k < 130 && dx == k && dy == 0, "13 px: slow");
    move(0, 70, 124), frame(), k = hu_stick_vec(&T.stick, &dx, &dy);
    check(k == 256 && dx == 0 && dy == -256 && T.stick.y0 == 150, "26 px: full speed, the centre has not moved");
    move(0, 170, 150), frame(), k = hu_stick_vec(&T.stick, &dx, &dy);
    check(dx == 256 && hu_stick_pull(&T.stick, &dx, &dy) == HU_STICK_FOLLOW && T.stick.x0 == 138, "far away: the centre follows, 32 px behind");
    move(0, 130, 150), frame(), hu_stick_vec(&T.stick, &dx, &dy);
    check(dx < 0, "... and turning back answers at once");
    move(0, 300, 210), frame();
    check(T.stick.finger == 1 && !hu_button_down(&T.a), "a finger that slides over a button stays the stick's");
    /* several fingers */
    down(1, 284, 204), frame();
    check(hit_a && hu_button_down(&T.a) && T.stick.finger == 1, "a second finger presses the button");
    frame();
    check(!hit_a && hu_button_down(&T.a), "... once, and holds it");
    down(2, 60, 60), frame();
    check(T.stick.finger == 1, "a third on the left: the stick keeps its finger");
    down(3, 236, 204), frame();
    check(hit_b && !hit_a && hu_button_down(&T.a), "the button beside it has a finger of its own");
    up(1), frame();
    check(!hu_button_down(&T.a) && hu_button_down(&T.b) && T.stick.finger == 1, "one lifted: the others stay");
    up(0), frame();
    check(!T.stick.finger, "the stick let go: a finger that was there before does not take it");
    up(2), up(3), frame(), frame();
    down(0, 60, 60), frame();
    down(0, 100, 160), frame();
    check(T.stick.finger == 1 && T.stick.x0 == 100, "lifted and put down between two updates: a new stick");
    /* a pause */
    hu_stick_drop(&T.stick), frame();
    check(!T.stick.finger, "dropped (a pause): the finger counts only once put down anew");
    up(0), frame();
    down(0, 284, 204), frame(), hu_button_drop(&T.a), frame();
    check(!hu_button_down(&T.a) && !hit_a, "... the button's too");
    up(0), frame();
    /* where */
    down(0, 284, 204 - 30), frame();
    check(hit_a, "8 px beside the button still press it");
    up(0), frame(), down(0, 200, 60), frame();
    check(!hit_a && !T.stick.finger, "the right half beside it: nothing");
    up(0), frame(), wide = 1, down(0, 200, 60), frame();
    check(hit_a, "... but the wide button takes it");
    up(0), frame(), wide = 0;
    ox = 60, oy = 16, vx0 = 110, vx1 = 310, bottom = 444;       /* a phone held upright: the sides cut, a taller screen */
    down(0, 274, 424), down(1, 111, 300), frame();
    check(T.a.x == 214 && T.a.y == 408 && hit_a && T.stick.finger == 2, "upright: 36 px from the corner the phone shows");
    /* the picture */
    hu_touch_load(200);
    int bad = 0;
    for (int i = 0; i < HU_TOUCH_TILES; i++) for (int j = 0; j < 64; j++) bad |= pic[i][j] > 15;
    check(tiles == HU_TOUCH_TILES && !bad && blue == HU_TOUCH_BLUE, "40 tiles, the blue in the kit's free colour");
    move(1, 141, 300), sprites = 0, hu_stick_draw(&T.stick, 200, 3);
    check(sprites == 5 && spr[0].tile == 200 + HU_TOUCH_KNOB && spr[1].x == 111 - 60 - 24 && spr[1].y == 300 - 16 - 24, "the stick is drawn under its finger");
    frame(), sprites = 0, hu_stick_draw(&T.stick, 200, 3);
    check(spr[0].x == 111 - 60 + 26 - 8, "the knob stops 26 px from the centre");
    sprites = 0, hu_button_draw(&T.a, 0, 200, 3), hu_button_icon(&T.a, &dx, &dy);
    check(sprites == 4 && spr[0].y == 408 - 24 + 1 && spr[0].tile == 200 + HU_TOUCH_DISC + 9 && dy == 408 - 8 + 1, "pressed: 1 px lower, its icon too");
    hu_button_drop(&T.a), sprites = 0, hu_button_draw(&T.a, 1, 200, 3);
    check(spr[0].y == 408 - 24 && spr[0].tile == 200 + HU_TOUCH_DISC + 18, "off: the grey one");
    hu_stick_drop(&T.stick), sprites = 0, hu_stick_draw(&T.stick, 200, 3);
    check(sprites == 0, "no finger: no stick to see");
    printf("%s (%d checks)\n", fail ? "FAILED" : "all passed", count);
    return fail;
}
