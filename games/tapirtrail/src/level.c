/*
 * Tapir Trail: a level's text -> its cells and what stands in it (levels/README.md: the characters).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tapirtrail/LICENSE.
 */
#include "game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FAIL(...) do { snprintf(err, (size_t)errlen, __VA_ARGS__); return -1; } while (0)

static int is_ground(int c) { return c == '#' || c == ':'; }

int level_parse(const char *text, level *l, char *err, int errlen)
{
    static char grid[LV_H][LV_W];                               /* the parts joined, filled here only */
    const char *line[LV_H];
    int len[LV_H], n = 0, wd = 0, in = 0, v, rows = 0, deep = 0, kind = 1;
    memset(l, 0, sizeof *l);
    memset(grid, '.', sizeof grid);
    for (const char *p = text; p; ) {                           /* the parts, from left to right, their last rows level */
        const char *e = strchr(p, '\n');
        int k = e ? (int)(e - p) : (int)strlen(p);
        while (k && (p[k - 1] == '\r' || p[k - 1] == ' ')) k--;
        int part = k >= 4 && !strncmp(p, "part", 4);
        if (in && n && (part || !k || !e)) {
            if (!part && k && !e && n < LV_H) line[n] = p, len[n++] = k, wd = k > wd ? k : wd;
            if (l->w + wd > LV_W) FAIL("more than %d columns", LV_W);
            for (int y = 0; y < n; y++) memcpy(&grid[LV_H - n + y][l->w], line[y], (size_t)len[y]);
            l->w = (int16_t)(l->w + wd);
            rows = n > rows ? n : rows;
            in = n = wd = 0;
        } else if (in && k) {
            if (n >= LV_H) FAIL("a part of more than %d rows", LV_H);
            line[n] = p, len[n++] = k, wd = k > wd ? k : wd;
        }
        if (part) in = 1;
        else if (!in && sscanf(p, "theme=%d", &v) == 1) l->theme = (uint8_t)v;
        else if (!in && sscanf(p, "music=%d", &v) == 1) l->music = (uint8_t)v;
        else if (!in && sscanf(p, "boss=%d", &v) == 1) kind = v;
        else if (!in && sscanf(p, "night=%d", &v) == 1) l->night = v != 0;
        else if (!in && sscanf(p, "frost=%d", &v) == 1) l->frost = v != 0;
        else if (!in && sscanf(p, "chase=%d", &v) == 1) l->chase = (int16_t)v;
        else if (!in && sscanf(p, "climb=%d", &v) == 1) l->climb = (int16_t)v;
        else if (!in && sscanf(p, "rows=%d", &v) == 1 && v > 0 && v <= LV_H) l->h = (int16_t)v;
        else if (!in && sscanf(p, "deep=%d", &v) == 1 && v > 0 && v < 9) deep = v;
        p = e ? e + 1 : NULL;
    }
    if (deep && rows) {                                         /* the last row goes on down */
        if (rows + deep > LV_H) FAIL("more than %d rows", LV_H);
        memmove(grid, grid[deep], sizeof grid - (size_t)deep * LV_W);
        for (int y = LV_H - deep; y < LV_H; y++)
            for (int x = 0; x < LV_W; x++) grid[y][x] = grid[LV_H - deep - 1][x] == '#' ? '#' : '.';
        rows += deep;
    }
    if (!rows) FAIL("no part");
    if (l->h > rows) rows = l->h;
    l->h = (int16_t)rows;
    char (*row)[LV_W] = &grid[LV_H - rows];
    int has_start = 0;
#define AT(cx, cy) ((cy) < 0 || (cy) >= rows || (cx) < 0 || (cx) >= l->w ? '.' : row[cy][cx])
#define ADD(what, list, n, max) do { if ((n) >= (max)) FAIL("too many %s (%d)", what, max); (list)[(n)++] = here; } while (0)
    for (int cy = 0; cy < rows; cy++) {
        for (int cx = 0; cx < l->w; cx++) {
            int c = row[cy][cx], cell = C_AIR;
            spot here = {(int16_t)(cx * CELL + CELL / 2), (int16_t)(cy * CELL + CELL)};
            switch (c) {
            case '.': case '\'': case 'x': case '~': case '*': break;
            case '#': cell = C_GROUND; break;
            case ':': cell = C_HOLLOW; break;
            case '-': cell = C_LEDGE; break;
            case 'u': cell = C_DAY; break;
            case 'j': cell = C_MOON; break;
            case '[': cell = C_DAYDOOR; break;
            case ']': cell = C_MOONDOOR; break;
            case '|': cell = C_DRAFT; break;
            case '!': l->haven = (int16_t)(l->climb ? cy : cx); break;
            case 's': ADD("springs", l->spring, l->nsprings, MAX_SPRINGS); break;
            case 'l': ADD("lily pads", l->lily, l->nlilies, MAX_LILIES); break;
            case 'n': ADD("bells", l->bell, l->nbells, MAX_BELLS); break;
            case '=': case '%':
                if (l->ncrumble >= MAX_CRUMBLE) FAIL("too many dry leaves and ice blocks (%d)", MAX_CRUMBLE);
                cell = c == '=' ? C_CRUMBLE : C_ICE;
                l->index[cy][cx] = l->ncrumble;
                l->crumble_cx[l->ncrumble][0] = (uint8_t)(cx & 255);
                l->crumble_cx[l->ncrumble][1] = (uint8_t)(cx >> 8);
                l->crumble_cy[l->ncrumble++] = (uint8_t)cy;
                break;
            case '^': case 'v':
                if (l->nthorns >= MAX_THORNS) FAIL("too many thorns (%d)", MAX_THORNS);
                cell = c == '^' ? C_THORN_U : C_THORN_D;
                l->index[cy][cx] = (uint8_t)l->nthorns++;
                break;
            case 'o': ADD("dewdrops", l->drop, l->ndrops, MAX_DROPS); break;
            case 'S': case 'C':                                 /* where one comes to life: on firm ground, all of its width */
                for (int d = -1; d <= 1; d++)
                    if (!is_ground(AT(cx + d, cy + 1)) && cx + d >= 0) FAIL("'%c' at column %d, row %d is not on firm ground", c, cx + 1, cy + 1);
                if (c == 'S') l->start = here, has_start++;
                else ADD("checkpoints", l->check, l->nchecks, MAX_CHECKS);
                break;
            case 'G': l->goal = here; l->has_goal = 1; break;
            case '1': case '2': case '3':
                l->calf[c - '1'] = here;
                l->calf_set[c - '1'] = 1;
                l->ncalves++;
                break;
            case 'a': case 'b': case 'd':
                l->pod_type[l->npods < MAX_PODS ? l->npods : 0] = c == 'a' ? SEED_STALK : c == 'b' ? SEED_BLOOM : SEED_VINE;
                ADD("pods", l->pod, l->npods, MAX_PODS);
                break;
            case 'D': case 'U':
                l->power_type[l->npowers < MAX_POWERS ? l->npowers : 0] = c == 'D' ? POW_DANDELION : POW_WATER;
                ADD("powers", l->power, l->npowers, MAX_POWERS);
                break;
            case 'g': ADD("gourds", l->gourd, l->ngourds, MAX_GOURDS); break;
            case 'm': {
                if (l->nmounds >= MAX_MOUNDS) FAIL("too many mounds (%d)", MAX_MOUNDS);
                if (cx > 255) FAIL("a mound past column 255");
                int h = STALK_H;
                for (int y = cy - 1; y >= 0 && !is_ground(AT(cx, y)); y--)
                    if (AT(cx, y) == '\'') { h = cy - y; break; }
                for (int k = 1; k <= h + 1; k++)
                    for (int d = -1; d <= 1; d++)
                        if (is_ground(AT(cx + d, cy + 1 - k))) FAIL("the mound at column %d, row %d: ground in the way of its stalk", cx + 1, cy + 1);
                if (!is_ground(AT(cx, cy + 1))) FAIL("the mound at column %d, row %d is not on the ground", cx + 1, cy + 1);
                l->mound[l->nmounds++] = (mound_def){(uint8_t)cx, (uint8_t)cy, (uint8_t)h};
                break;
            }
            case 'H': case 'V': {
                if (l->npuffs >= MAX_PUFFS) FAIL("too many puffs (%d)", MAX_PUFFS);
                int to = -1;
                if (c == 'H') {
                    for (int d = 1; d < l->w && to < 0 && AT(cx + d, cy) != 'H'; d++) if (AT(cx + d, cy) == 'x') to = cx + d;
                    for (int d = 1; d < l->w && to < 0; d++) if (AT(cx - d, cy) == 'x') to = cx - d;
                } else {
                    for (int d = 1; d < rows && to < 0; d++) if (AT(cx, cy + d) == 'x') to = cy + d;
                    for (int d = 1; d < rows && to < 0; d++) if (AT(cx, cy - d) == 'x') to = cy - d;
                }
                if (to < 0) FAIL("the puff at column %d, row %d has no x", cx + 1, cy + 1);
                puff_def p = {(int16_t)(cx * CELL + CELL / 2 - PUFF_W / 2), (int16_t)(cy * CELL), 0, 0, 0};
                p.x1 = c == 'H' ? (int16_t)(to * CELL + CELL / 2 - PUFF_W / 2) : p.x0;
                p.y1 = c == 'V' ? (int16_t)(to * CELL) : p.y0;
                p.dist = (int16_t)(abs(p.x1 - p.x0) + abs(p.y1 - p.y0));
                l->puff[l->npuffs++] = p;
                break;
            }
            case 'r': case 'h': case 't': case 'w': case 'p': case 'k': case 'c': case 'e': case 'q': case 'i': case 'z': {
                static const char kinds[] = "rhtwpkceqiz";
                if (l->nfoes >= MAX_FOES) FAIL("too many husks (%d)", MAX_FOES);
                l->foe[l->nfoes++] = (foe_def){here.x, here.y, (uint8_t)(strchr(kinds, c) - kinds), here.x, here.y};
                foe_def *f = &l->foe[l->nfoes - 1];
                if (c == 'c') {                                 /* as far as the x in its row, or its column; else three cells down */
                    int to = 0;
                    for (int d = 1; d < 24 && !to; d++) for (int s = -1; s <= 1; s += 2) {
                        if (!to && AT(cx + s * d, cy) == 'x') to = 1, f->x1 = (int16_t)(here.x + s * d * CELL);
                        if (!to && AT(cx, cy + s * d) == 'x') to = 1, f->y1 = (int16_t)(here.y + s * d * CELL);
                    }
                    if (!to) FAIL("the caltrop at column %d, row %d has no x", cx + 1, cy + 1);
                }
                if (c == 'i') {                                 /* it hangs from the ground above: its point 24 px lower */
                    if (!is_ground(AT(cx, cy - 1))) FAIL("the icicle at column %d, row %d hangs from nothing", cx + 1, cy + 1);
                    f->y = (int16_t)(cy * CELL + 24);
                }
                if (!strchr("wkceiz", c) && !is_ground(AT(cx, cy + 1)) && AT(cx, cy + 1) != '-')
                    FAIL("the husk at column %d, row %d stands on nothing", cx + 1, cy + 1);
                break;
            }
            case 'B': l->boss = (uint8_t)kind; l->boss_at = here; break;
            default: FAIL("row %d, column %d: '%c' is no level character", cy + 1, cx + 1, c);
            }
            l->cell[cy][cx] = (uint8_t)cell;
        }
    }
    /* what lies inside hollow ground is hidden with it; then each hollow gets its number (l->index: 1, 2 ...) */
    for (int pass = 0; pass < 2; pass++)
        for (int cy = 0; cy < rows; cy++)
            for (int i = 0; i < l->w; i++) {
                int cx = pass ? l->w - 1 - i : i;
                if (l->cell[cy][cx] == C_AIR && !strchr(".'x~*!", row[cy][cx]) &&
                    ((cx && l->cell[cy][cx - 1] == C_HOLLOW) || (cx + 1 < l->w && l->cell[cy][cx + 1] == C_HOLLOW)))
                    l->cell[cy][cx] = C_HOLLOW;
            }
    for (int cy = 0; cy < rows; cy++)
        for (int cx = 0; cx < l->w; cx++) {
            if (l->cell[cy][cx] != C_HOLLOW || l->index[cy][cx]) continue;
            if (l->nhollows >= 31) FAIL("too many hollows (%d)", 31);
            l->nhollows++;
            for (int more = 1, first = 1; more; first = 0) {    /* it spreads until it stands still */
                more = first;
                l->index[cy][cx] = l->nhollows;
                for (int y = 0; y < rows; y++)
                    for (int x = 0; x < l->w; x++)
                        if (l->cell[y][x] == C_HOLLOW && !l->index[y][x] &&
                            ((x && l->cell[y][x - 1] == C_HOLLOW && l->index[y][x - 1] == l->nhollows) ||
                             (x + 1 < l->w && l->cell[y][x + 1] == C_HOLLOW && l->index[y][x + 1] == l->nhollows) ||
                             (y && l->cell[y - 1][x] == C_HOLLOW && l->index[y - 1][x] == l->nhollows) ||
                             (y + 1 < rows && l->cell[y + 1][x] == C_HOLLOW && l->index[y + 1][x] == l->nhollows)))
                            l->index[y][x] = l->nhollows, more = 1;
            }
        }
    for (int i = 0; i < l->nchecks; i++)                        /* from left to right (the map's levels, the way through) */
        for (int k = i + 1; k < l->nchecks; k++)
            if (l->check[k].x < l->check[i].x) { spot t = l->check[i]; l->check[i] = l->check[k]; l->check[k] = t; }
    /* the basins: from each full surface (or the only one) down and to the sides, as far as the ground lets it */
    for (int pass = 0; pass < 2; pass++)
        for (int cy = 0; cy < rows; cy++)
            for (int cx = 0; cx < l->w; cx++) {
                if (row[cy][cx] != (pass ? '~' : '*')) continue;
                int p = l->pool[cy][cx];
                if (p) {                                        /* its surface while shut */
                    if (pass) l->pool_lo[p - 1] = (int16_t)(cy * CELL + WATER_DY);
                    continue;
                }
                if (l->npools >= MAX_POOLS) FAIL("too many basins (%d)", MAX_POOLS);
                l->pool_hi[l->npools] = (int16_t)(cy * CELL + WATER_DY);
                l->pool_lo[l->npools] = pass ? l->pool_hi[l->npools] : (int16_t)(rows * CELL);
                l->pool[cy][cx] = p = ++l->npools;
                for (int more = 1; more; ) {
                    more = 0;
                    for (int y = cy; y < rows; y++)
                        for (int x = 0; x < l->w; x++) {
                            if (l->pool[y][x] || l->cell[y][x] == C_GROUND) continue;       /* (a hollow under water is full of it) */
                            if (!((x && l->pool[y][x - 1] == p) || (x + 1 < l->w && l->pool[y][x + 1] == p) || (y > cy && l->pool[y - 1][x] == p) ||
                                  (y + 1 < rows && l->pool[y + 1][x] == p))) continue;
                            if (!x || x == l->w - 1 || y == rows - 1) FAIL("the basin at column %d, row %d leaks at column %d, row %d", cx + 1, cy + 1, x + 1, y + 1);
                            l->pool[y][x] = (uint8_t)p, more = 1;
                        }
                }
            }
    for (int i = 0; i < l->npools; i++) {                       /* empty: the surface lies on its deepest ground */
        int deep_ = 0;
        for (int y = 0; y < rows; y++) for (int x = 0; x < l->w; x++) if (l->pool[y][x] == i + 1) deep_ = y + 1;
        if (l->pool_lo[i] > deep_ * CELL) l->pool_lo[i] = (int16_t)(deep_ * CELL + WATER_DY);
    }
    for (int i = 0; i < l->nsprings; i++) {                     /* a spring fills the basin nearest to it */
        int best = 9999;
        for (int y = 0; y < rows; y++) for (int x = 0; x < l->w; x++) if (l->pool[y][x]) {
            int d = abs(x * CELL + 8 - l->spring[i].x) + abs(y * CELL + 8 - l->spring[i].y) / 4;
            if (d < best) best = d, l->spring_pool[i] = (uint8_t)(l->pool[y][x] - 1);
        }
        if (best == 9999) FAIL("a spring and no basin (%s)", "* or ~");
    }
    for (int i = 0; i < l->nlilies; i++) {
        int x = l->lily[i].x / CELL, y = l->lily[i].y / CELL - 1;
        if (!l->pool[y][x]) FAIL("the lily pad at column %d, row %d lies in no basin", x + 1, y + 1);
        l->lily_pool[i] = (uint8_t)(l->pool[y][x] - 1);
        while (y < rows && l->cell[y][x] != C_GROUND) y++;
        l->lily_floor[i] = (int16_t)(y * CELL - 6);
    }
    for (int i = 0; i < l->nbells; i++)                         /* a door never shuts on whoever rings */
        for (int y = 0; y < rows; y++) for (int x = 0; x < l->w; x++)
            if ((l->cell[y][x] == C_DAYDOOR || l->cell[y][x] == C_MOONDOOR) && abs(x - l->bell[i].x / CELL) < 3 && abs(y - l->bell[i].y / CELL + 1) < 3)
                FAIL("the door at column %d, row %d is too near a bell", x + 1, y + 1);
    if (l->frost)
        for (int y = 1, n_ = 0; y < rows; y++) for (int x = 0; x < l->w; x++)
            if (l->cell[y][x] == C_GROUND && l->cell[y - 1][x] != C_GROUND && n_ < MAX_TOPS) l->top[y][x] = (uint16_t)++n_;
    if ((l->chase || l->climb) && !l->haven) FAIL("dust, and no end for it (%s)", "!");
    for (int cx = 0; cx < l->w; cx++) {                         /* the pits: no ground at the bottom; the dark begins at the rims */
        int top[2] = {-1, -1};
        l->pit[cx] = 255;
        for (int cy = 0; cy < rows; cy++) if (l->cell[cy][cx] == C_GROUND) top[0] = cy;
        if (top[0] == rows - 1) continue;
        for (int side = 0; side < 2; side++) {
            int x = cx;
            while (x >= 0 && x < l->w && l->cell[rows - 1][x] != C_GROUND) x += side ? 1 : -1;
            top[side] = -1;
            if (x < 0 || x >= l->w) continue;
            for (top[side] = rows - 1; top[side] > 0 && l->cell[top[side] - 1][x] == C_GROUND; ) top[side]--;
        }
        int rim = top[0] > top[1] ? top[0] : top[1];
        if (top[0] > 0 && top[1] > 0) {                         /* flat, at the lower rim: but in sight from the higher one */
            int up = top[0] < top[1] ? top[0] : top[1];
            if (rim > up + 6) rim = up + 6;
        }
        if (rim > 0) l->pit[cx] = (uint8_t)rim;
    }
    if (has_start != 1) FAIL("%d starts (S)", has_start);
    if (!l->has_goal && !l->boss) FAIL("no old tree (G) and no boss (B)");
    return 0;
}
