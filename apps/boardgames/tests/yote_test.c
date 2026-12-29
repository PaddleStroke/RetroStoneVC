/*
 * Yoté: the rules' test (men set down, steps, jumps and the second man, the men in the hand safe, the ends: no man left,
 * three each, nobody moving, the quiet count), the notation, undo, the bit tricks against a plain reading of the rules
 * on whole random games. No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <string.h>

#include "games/yote.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static yotgame G;

static int at(const char *s)                    /* 0 empty, else player + 1 */
{
    const yotpos *p = yot_pos(&G);
    int h = yot_hole(s);
    return p->men[0] >> h & 1 ? 1 : p->men[1] >> h & 1 ? 2 : 0;
}

/* a position: the players' holes, the men in their hands, the side to move */
static void setup(const char *p0, const char *p1, int hand0, int hand1, int side)
{
    yot_new(&G);
    yotpos *p = &G.pos[0];
    const char *l[2] = {p0, p1};
    for (int k = 0; k < 2; k++)
        for (const char *t = l[k]; *t; t++) {
            if (*t == ' ') continue;
            p->men[k] |= 1u << yot_hole(t);
            t++;
        }
    p->hand[0] = (uint8_t)hand0;
    p->hand[1] = (uint8_t)hand1;
    p->side = (uint8_t)side;
}

static void test_turns(void)
{
    yot_new(&G);
    const yotpos *p = yot_pos(&G);
    yotmove m[YOT_MAX_MOVES];
    CHECK(yot_legal(p, m) == 30 && p->side == 0 && p->hand[0] == 12 && p->hand[1] == 12);
    CHECK(yot_script(&G, "c3 a1 c3c4 a1b1"));   /* a man may step before all are down */
    p = yot_pos(&G);
    CHECK(at("c4") == 1 && at("c3") == 0 && at("b1") == 2 && p->hand[0] == 11 && p->hand[1] == 11 && p->quiet == 2);
    CHECK(!yot_script(&G, "c4"));               /* taken */
    CHECK(!yot_script(&G, "b1"));               /* the enemy's */
    CHECK(!yot_script(&G, "c4d5"));             /* not slanted */
    CHECK(!yot_script(&G, "c4e4"));             /* nobody to jump */
    CHECK(!yot_script(&G, "b1b2"));             /* not one's own */
    CHECK(!yot_script(&G, "xb1"));              /* no jump before */
    CHECK(!yot_script(&G, "g1") && !yot_script(&G, "a6") && !yot_script(&G, "c4c") && !yot_script(&G, "?"));
    CHECK(G.ply == 4);
    CHECK(yot_script(&G, "f5") && yot_pos(&G)->quiet == 0);   /* a man set down starts the count again */
    setup("f1 a2", "d4", 0, 5, 0);              /* no step or jump round the edges */
    CHECK(!yot_script(&G, "f1a2") && !yot_script(&G, "a2f1"));
}

static void test_jumps(void)
{
    setup("c3", "d3 a1 f5", 2, 4, 0);
    CHECK(yot_jumpers(yot_pos(&G), 0) == 1u << yot_hole("c3") && yot_victims(yot_pos(&G), 0) == 1u << yot_hole("d3"));
    CHECK(yot_script(&G, "c3e3"));
    const yotpos *p = yot_pos(&G);
    CHECK(p->last == 1 && yot_ahead(p) == 1);  /* the jump counts once the men are as many */
    CHECK(p->taking && p->side == 0 && at("e3") == 1 && !at("c3") && !at("d3") && yot_left(p, 1) == 6);
    CHECK(!yot_script(&G, "a1") && !yot_script(&G, "xe3") && !yot_script(&G, "xb2") && !yot_script(&G, "e3e4"));
    CHECK(yot_script(&G, "xa1"));               /* any of them */
    p = yot_pos(&G);
    CHECK(!p->taking && p->side == 1 && !at("a1") && at("f5") == 2 && yot_left(p, 1) == 5 && p->hand[1] == 4);
    setup("c3", "d3", 2, 4, 0);                 /* none left on the ground: no second one, the hand is safe */
    CHECK(yot_script(&G, "c3e3"));
    p = yot_pos(&G);
    CHECK(!p->taking && p->side == 1 && yot_left(p, 1) == 4 && yot_over(p) == YOT_PLAY);
    setup("c3", "d3 e3 c4 c5 b3 a3 c2 c1", 2, 4, 0);   /* no empty hole beyond, any way */
    CHECK(!yot_jumpers(yot_pos(&G), 0));
    setup("e3 b1", "f3 a1 e2 b2", 2, 4, 0);     /* nor past the edge; e2 and b2 up and down */
    CHECK(yot_jumpers(yot_pos(&G), 0) == (1u << yot_hole("e3") | 1u << yot_hole("b1")));
    CHECK(yot_victims(yot_pos(&G), 0) == (1u << yot_hole("e2") | 1u << yot_hole("b2")));
    CHECK(yot_script(&G, "e3e1 xb2"));
    setup("c3 e5", "d3 a1 e4", 2, 4, 0);        /* one jump a turn, and never forced */
    CHECK(yot_script(&G, "c3e3 xa1") && yot_pos(&G)->side == 1);
    setup("c3", "d3 a1", 2, 4, 0);
    CHECK(yot_script(&G, "f1") && yot_pos(&G)->side == 1);
}

static void test_ends(void)
{
    setup("c3 a5", "d3 f1", 0, 0, 0);           /* the last two at once */
    CHECK(yot_script(&G, "c3e3") && yot_over(yot_pos(&G)) == YOT_PLAY);
    CHECK(yot_script(&G, "xf1") && yot_over(yot_pos(&G)) == YOT_WIN0);
    CHECK(!yot_script(&G, "a5a4"));
    setup("c3 a5", "d3", 0, 0, 1);              /* the other way round */
    CHECK(yot_script(&G, "d3b3 xa5") && yot_over(yot_pos(&G)) == YOT_WIN1);
    setup("a1 a2 a3", "f1 f2 f3", 0, 0, 0);     /* three each */
    CHECK(yot_over(yot_pos(&G)) == YOT_DRAW);
    setup("a1 a2 e3", "f1 f2", 0, 1, 0);        /* the hand counts */
    CHECK(yot_over(yot_pos(&G)) == YOT_DRAW);
    setup("a1 a2 a3", "f1 f2 f3", 0, 1, 0);
    CHECK(yot_over(yot_pos(&G)) == YOT_PLAY);
    setup("a1 a2 e3", "d3 f2 f1", 0, 0, 0);     /* a jump right away: played on */
    CHECK(yot_over(yot_pos(&G)) == YOT_PLAY);
    CHECK(yot_script(&G, "e3c3 xf2") && yot_over(yot_pos(&G)) == YOT_DRAW);
    setup("a1 a2 e3", "d3 f2 f1", 0, 0, 1);
    CHECK(yot_over(yot_pos(&G)) == YOT_PLAY && yot_script(&G, "d3f3"));   /* both could */
    /* nobody moves: more men win */
    setup("a1", "b1 c1 a2 a3", 0, 0, 0);
    CHECK(yot_over(yot_pos(&G)) == YOT_WIN1);
    setup("a1", "b1 c1 a2 a3", 0, 0, 1);
    CHECK(yot_over(yot_pos(&G)) == YOT_PLAY);
    setup("a1", "b1 c1 a2 a3", 1, 0, 0);        /* a man in the hand: a move */
    CHECK(yot_over(yot_pos(&G)) == YOT_PLAY);
    /* the quiet count: the men are counted */
    for (int k = 0; k < 6; k++) {               /* as many each (k 1 ..): nobody jumped, or the last who did wins */
        setup(k & 1 ? "a1 b3 b4 b5" : "a1 b3 b4 b5 a5", k && !(k & 1) ? "f1 e5 e4 e3 f5" : "f1 e5 e4 e3", 0, 0, 0);
        int last = k < 3 ? 0 : k < 5 ? 2 : 1, end = !k || k > 4 ? YOT_WIN0 : k < 3 ? YOT_DRAW : YOT_WIN1;
        G.pos[0].last = (uint8_t)last;
        static const char *walk[4] = {"a1a2", "f1f2", "a2a1", "f2f1"};
        int i = 0;
        while (yot_over(yot_pos(&G)) == YOT_PLAY && i < 200) CHECK(yot_script(&G, walk[i++ % 4]));
        CHECK(i == YOT_QUIET && yot_over(yot_pos(&G)) == end);
    }
}

/* the same rules read hole by hole, to hold the bits against */
static int plain(const yotpos *p, int c[YOT_N], yotmove *out)
{
    int n = 0, me = p->side + 1;
    for (int h = 0; h < YOT_N; h++) c[h] = p->men[0] >> h & 1 ? 1 : p->men[1] >> h & 1 ? 2 : 0;
    for (int h = 0; h < YOT_N; h++) {
        if (p->taking) {
            if (c[h] == 3 - me) out[n++] = (yotmove){YOT_TAKE, (uint8_t)h, (uint8_t)h};
            continue;
        }
        if (!c[h] && p->hand[p->side]) out[n++] = (yotmove){YOT_PLACE, (uint8_t)h, (uint8_t)h};
        if (c[h] != me) continue;
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++) {
                int x = h % YOT_W + dx, y = h / YOT_W + dy;
                if (!dx == !dy || x < 0 || y < 0 || x >= YOT_W || y >= YOT_H) continue;
                if (!c[YOT_AT(x, y)]) { out[n++] = (yotmove){YOT_STEP, (uint8_t)h, (uint8_t)YOT_AT(x, y)}; continue; }
                if (c[YOT_AT(x, y)] == me) continue;
                x += dx, y += dy;
                if (x < 0 || y < 0 || x >= YOT_W || y >= YOT_H || c[YOT_AT(x, y)]) continue;
                out[n++] = (yotmove){YOT_JUMP, (uint8_t)h, (uint8_t)YOT_AT(x, y)};
            }
    }
    return n;
}

static uint32_t rnd;
static int next(int n)
{
    rnd = rnd * 1103515245u + 12345u;
    return (int)((rnd >> 16) % (uint32_t)n);
}

static void test_random(void)
{
    int ends[4] = {0}, longest = 0;
    static char all[YOT_MAX_PLY * 5 + 1];
    static yotgame again;
    for (int game = 0; game < 1000; game++) {
        rnd = (uint32_t)game * 40503u + 3;
        yot_new(&G);
        size_t len = 0;
        all[0] = 0;
        while (yot_over(yot_pos(&G)) == YOT_PLAY) {
            const yotpos *p = yot_pos(&G);
            yotmove m[YOT_MAX_MOVES], q[YOT_MAX_MOVES];
            int c[YOT_N], n = yot_legal(p, m), k = plain(p, c, q), same = n == k;
            CHECK(n > 0 && n <= YOT_MAX_MOVES);
            for (int i = 0; i < n; i++) {
                int found = 0;
                for (int j = 0; j < k; j++) found |= !memcmp(&m[i], &q[j], sizeof m[i]);
                same &= found;
            }
            CHECK(same);
            yotmove one = m[next(n)];
            for (int i = 0; i < n; i++) if (m[i].kind == YOT_JUMP && next(3)) one = m[i];
            int left = yot_left(p, !p->side), side = p->side;
            CHECK(yot_play(&G, one));
            p = yot_pos(&G);
            CHECK(!(p->men[0] & p->men[1]) && !((p->men[0] | p->men[1]) >> YOT_N));
            CHECK(yot_left(p, !side) == left - (one.kind >= YOT_JUMP));
            char s[8];
            yot_name(one, s);
            len += (size_t)sprintf(all + len, "%s%s", len ? " " : "", s);
        }
        ends[yot_over(yot_pos(&G))]++;
        if (G.ply > longest) longest = G.ply;
        yot_new(&again);                        /* the notation plays the same game */
        CHECK(yot_script(&again, all) && again.ply == G.ply && !memcmp(yot_pos(&again), yot_pos(&G), sizeof(yotpos)));
        while (yot_undo(&G)) {}
        CHECK(yot_pos(&G)->hand[0] == 12 && !yot_pos(&G)->men[0] && !yot_undo(&G));
    }
    CHECK(ends[YOT_WIN0] > 0 && ends[YOT_WIN1] > 0 && ends[YOT_DRAW] > 0);
    CHECK((4 * YOT_MEN) * YOT_QUIET + 4 * YOT_MEN <= YOT_MAX_PLY);   /* no game can fill the list */
    printf("random games: %d / %d / draws %d, the longest %d moves\n", ends[YOT_WIN0], ends[YOT_WIN1], ends[YOT_DRAW],
           longest);
}

int main(void)
{
    test_turns();
    test_jumps();
    test_ends();
    test_random();
    printf("yote: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
