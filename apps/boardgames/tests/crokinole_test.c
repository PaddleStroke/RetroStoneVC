/*
 * Crokinole: the rules' test (the board, the physics' repeatability, the hole and a disc too fast for it, the pegs, the
 * edge, what a shot must touch or reach, the discs lost with it, the outer line, the points, the rounds and who starts
 * them, the end and its ties, four players in teams, the notation, undo, long random games keeping every disc). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <string.h>

#include "games/crokinole.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static crk_pos P;
static crk_game G;

/* a disc set on the board (or in the hole, the ditch) as if shot before */
static int put(crk_pos *p, int team, float x, float y, int down)
{
    cue_ball *b = &p->w.b[p->w.n];
    memset(b, 0, sizeof *b);
    b->x = x;
    b->y = y;
    b->r = CRK_R;
    b->m = 1;
    b->down = down;
    p->team[p->w.n] = (int8_t)team;
    p->shot++;
    return p->w.n++;
}

/* no two discs on each other, on the board or in the ditch; those on the board inside the outer line */
static int sound(const crk_pos *p)
{
    for (int i = 1; i < p->w.n; i++) {
        const cue_ball *a = &p->w.b[i];
        if (a->down == CRK_TWENTY) continue;
        if (a->down == CRK_ON && crk_dist(a) + CRK_R > CRK_LINE + 0.01f) return 0;
        if (a->down == CRK_OUT && fabsf(crk_dist(a) - CRK_DITCH) > 0.01f) return 0;
        for (int j = i + 1; j < p->w.n; j++) {
            const cue_ball *b = &p->w.b[j];
            if (b->down == a->down && hypotf(a->x - b->x, a->y - b->y) < 2 * CRK_R - 0.05f) return 0;
        }
    }
    return 1;
}

static void test_new(void)
{
    static const int WANT[CRK_VARIANTS][2] = {{2, 8}, {2, 12}, {4, 12}};
    for (int v = 0; v < CRK_VARIANTS; v++) {
        crk_new(&P, v, 2);
        CHECK(P.rounds == WANT[v][0] && P.discs == WANT[v][1] && P.w.n == 1 && P.turn == 0 && P.status == CRK_PLAY);
        CHECK(P.rounds * P.discs * 2 <= CRK_HIST && 2 * P.discs + 1 <= CUE_MAX);
        CHECK(crk_left(&P, 0) == P.discs && crk_left(&P, 1) == P.discs && !crk_score(&P, 0) && !crk_score(&P, 1));
    }
    cue_table t;
    crk_table(&t);
    for (int k = 0; k < t.nposts; k++) {        /* the pegs on the 15's line, a disc's room between two */
        int j = (k + 1) % t.nposts;
        CHECK(fabsf(hypotf(t.post_x[k] - 50, t.post_y[k] - 50) - CRK_RING15) < 0.001f);
        CHECK(hypotf(t.post_x[k] - t.post_x[j], t.post_y[k] - t.post_y[j]) > 2 * (CRK_R + CRK_PEG_R) + 2);
    }
}

/* the same shot, the same result, to the last bit */
static void test_repeat(void)
{
    crk_pos a, b;
    cue_events ea, eb;
    crk_new(&a, 1, 2);
    crk_new(&b, 1, 2);
    static const int S[4][3] = {{0, 27000, 390}, {60, 9100, 700}, {-400, 28000, 900}, {0, 9000, 640}};
    for (int k = 0; k < 4; k++) {
        CHECK(crk_shot(&a, S[k][0], S[k][1], S[k][2], &ea, NULL) && crk_shot(&b, S[k][0], S[k][1], S[k][2], &eb, NULL));
        CHECK(!memcmp(&a, &b, sizeof a) && !memcmp(&ea, &eb, sizeof ea));
    }
}

static void test_hole(void)
{
    crk_new(&P, 0, 2);
    int pow = crk_power_for(43);
    CHECK(fabsf(crk_roll(pow) - 43) < 0.3f);
    CHECK(crk_shot(&P, 0, 27000, pow, NULL, NULL));
    CHECK(P.w.b[1].down == CRK_TWENTY && P.foul == CRK_GOOD && crk_points(&P, 0) == 20 && crk_holed(&P, 0) == 1);
    CHECK(P.turn == 1 && crk_left(&P, 0) == P.discs - 1 && !crk_on(&P, 0));
    CHECK(crk_shot(&P, 0, 9000, pow, NULL, NULL) && crk_points(&P, 1) == 20);   /* the same from the other side */
    crk_new(&P, 0, 2);                          /* too fast: over the hole, off the board, its shooter's disc lost */
    CHECK(crk_shot(&P, 0, 27000, 900, NULL, NULL));
    CHECK(P.w.b[1].down == CRK_OUT && P.w.b[1].y < 10 && P.foul == CRK_SHORT && !crk_points(&P, 0) && sound(&P));
    crk_new(&P, 0, 2);                          /* straight at a peg: thrown back */
    cue_table t;
    crk_table(&t);
    float x, y;
    crk_spot(&P, 0, 0, &x, &y);
    int ang = cue_angle(t.post_x[1] - x, t.post_y[1] - y);
    float dist;
    CHECK(crk_ray(&P.w, x, y, cosf((float)ang * CUE_PI / 18000), sinf((float)ang * CUE_PI / 18000), &dist) == -2);
    cue_events e;
    CHECK(crk_shot(&P, 0, ang, 700, &e, NULL) && (e.rail & 1) && P.w.b[1].y > 50);
}

static void test_open(void)
{
    crk_new(&P, 0, 2);                          /* an open board: short of the 15's line, lost */
    CHECK(crk_shot(&P, 0, 27000, crk_power_for(20), NULL, NULL));
    CHECK(P.foul == CRK_SHORT && P.gone == 1u << 1 && P.w.b[1].down == CRK_OUT && P.w.b[1].y > 90);
    crk_new(&P, 0, 2);                          /* touching that line is enough, for ten points */
    CHECK(crk_shot(&P, 0, 27000, crk_power_for(25.5f), NULL, NULL));
    CHECK(P.foul == CRK_GOOD && crk_points(&P, 0) == 10);
    crk_new(&P, 0, 2);                          /* its own disc driven there: good too */
    int i = put(&P, 0, 50, 70, CRK_ON);
    CHECK(crk_shot(&P, 0, 27000, 470, NULL, NULL));
    CHECK(P.foul == CRK_GOOD && P.w.b[i].down != CRK_OUT && crk_dist(&P.w.b[i]) < 17);
    crk_new(&P, 0, 2);                          /* neither there: both lost */
    put(&P, 0, 50, 85, CRK_ON);
    CHECK(crk_shot(&P, 0, 27000, 120, NULL, NULL) && P.foul == CRK_SHORT);
    CHECK(P.w.b[1].down == CRK_OUT && P.w.b[2].down == CRK_OUT && sound(&P));
}

static void test_must_touch(void)
{
    crk_new(&P, 0, 2);
    int a = put(&P, 1, 30, 50, CRK_ON), b = put(&P, 0, 50, 66, CRK_ON);
    crk_pos q = P;                              /* its own disc into the hole, theirs untouched: all of it lost */
    CHECK(crk_shot(&q, 0, 27000, 520, NULL, NULL) && q.foul == CRK_MISSED);
    CHECK(q.w.b[b].down == CRK_OUT && q.w.b[3].down == CRK_OUT && q.w.b[a].down == CRK_ON && !crk_points(&q, 0));
    q = P;                                      /* the shot straight at theirs */
    float x, y;
    crk_spot(&q, 0, -400, &x, &y);
    CHECK(crk_shot(&q, -400, cue_angle(30 - x, 50 - y), 600, NULL, NULL) && q.foul == CRK_GOOD);
    CHECK(q.w.b[b].down == CRK_ON && (q.w.b[a].x != 30 || q.w.b[a].down != CRK_ON));
    crk_new(&P, 0, 2);                          /* through its own disc: good */
    a = put(&P, 1, 50, 60, CRK_ON);
    put(&P, 0, 50, 70, CRK_ON);
    CHECK(crk_shot(&P, 0, 27000, 700, NULL, NULL) && P.foul == CRK_GOOD);
    crk_new(&P, 0, 2);                          /* theirs knocked off: good, and the board open after it */
    a = put(&P, 1, 50, 80, CRK_ON);
    CHECK(crk_shot(&P, 0, 27000, 1000, NULL, NULL) && P.foul == CRK_GOOD);
    CHECK(P.w.b[a].down == CRK_OUT && !crk_on(&P, 1) && sound(&P));
}

static void test_points(void)
{
    static const struct { float d; int n; } W[] = {{4, 15}, {CRK_RING15 - CRK_R - 0.1f, 15}, {CRK_RING15 - CRK_R + 0.1f, 10},
        {CRK_RING10 - CRK_R - 0.1f, 10}, {CRK_RING10 - CRK_R + 0.1f, 5}, {CRK_LINE - CRK_R - 0.1f, 5},
        {CRK_LINE - CRK_R + 0.1f, 0}};
    for (unsigned k = 0; k < sizeof W / sizeof W[0]; k++) {
        crk_new(&P, 0, 2);
        int i = put(&P, 0, 50 + W[k].d, 50, CRK_ON);
        CHECK(crk_worth(&P.w.b[i]) == W[k].n && crk_points(&P, 0) == W[k].n && !crk_points(&P, 1));
    }
    crk_new(&P, 0, 2);                          /* at rest on the outer line after a shot: in the ditch */
    int i = put(&P, 1, 50, 50 - CRK_LINE + CRK_R - 0.5f, CRK_ON);
    put(&P, 1, 50, 60, CRK_ON);
    CHECK(crk_shot(&P, 0, 27000, 400, NULL, NULL) && P.w.b[i].down == CRK_OUT && P.gone >> i & 1);
}

/* the rounds: each side starts one in turn, the points added, the end and its ties */
static void test_rounds(void)
{
    crk_game_new(&G, 0, 2);
    CHECK(G.end_ply == -1);
    for (int k = 0; k < 16; k++) CHECK(crk_now(&G)->turn == (k & 1) && crk_play(&G, 0, k & 1 ? 9000 : 27000, 430, NULL));
    const crk_pos *p = crk_now(&G);
    CHECK(p->round == 1 && p->shot == 0 && p->turn == 1 && p->w.n == 1 && G.end_ply == 16 && G.end.w.n == 17);
    CHECK(p->total[0] == crk_points(&G.end, 0) && p->total[1] == crk_points(&G.end, 1) && p->total[0] == 160);
    CHECK(p->twenties[0] == 8 && p->twenties[1] == 8 && crk_score(p, 0) == 160);
    CHECK(crk_undo(&G) && crk_now(&G)->round == 0 && crk_left(crk_now(&G), 1) == 1 && G.end_ply == -1);
    CHECK(crk_play(&G, 0, 9000, 430, NULL) && crk_now(&G)->round == 1);
    for (int k = 0; k < 16; k++) CHECK(crk_play(&G, 0, k & 1 ? 27000 : 9000, k == 15 ? 900 : 430, NULL));
    p = crk_now(&G);
    CHECK(p->status == CRK_WIN1 && p->total[1] == 320 && p->total[0] == 300 && crk_score(p, 0) == 300 && p->w.n == 17);
    CHECK(!crk_play(&G, 0, 27000, 430, NULL) && G.ply == 32);
    for (int k = 0; k < 3; k++) {               /* the same points: the most twenties, else a draw */
        crk_new(&P, 0, 2);
        P.round = 1;
        P.turn = 0;
        P.total[0] = P.total[1] = 100;
        P.twenties[0] = 2;
        P.twenties[1] = 1 + k;
        for (int i = 0; i < 15; i++) put(&P, i & 1, 0, 0, CRK_OUT);
        for (int i = 1; i < 16; i++) {          /* (lying in the ditch) */
            P.w.b[i].x = 50 + CRK_DITCH * cosf((float)i * 0.3f);
            P.w.b[i].y = 50 + CRK_DITCH * sinf((float)i * 0.3f);
        }
        CHECK(crk_shot(&P, 0, 27000, 900, NULL, NULL));
        CHECK(P.status == (k == 0 ? CRK_WIN0 : k == 1 ? CRK_DRAW : CRK_WIN1));
    }
}

static void test_four(void)
{
    crk_new(&P, 0, 4);
    for (int s = 0; s < 4; s++) {               /* each from their own quarter, straight at the hole */
        float x, y;
        CHECK(P.turn == s && crk_team(&P, s) == (s & 1));
        crk_spot(&P, s, 0, &x, &y);
        static const float AT[4][2] = {{50, 90}, {90, 50}, {50, 10}, {10, 50}};
        CHECK(fabsf(x - AT[s][0]) < 0.01f && fabsf(y - AT[s][1]) < 0.01f);
        CHECK(crk_shot(&P, 0, (27000 + 36000 - 9000 * s) % 36000, 430, NULL, NULL));
    }
    CHECK(crk_points(&P, 0) == 40 && crk_points(&P, 1) == 40 && crk_left(&P, 0) == 6 && P.turn == 0);
}

static void test_legal(void)
{
    int a, b, c, n;
    cue_world w;
    CHECK(crk_parse("-120:27000:420 x", &a, &b, &c, &n) && a == -120 && b == 27000 && c == 420 && n == 14);
    CHECK(!crk_parse("12:7", &a, &b, &c, &n) && !crk_parse("", &a, &b, &c, &n));
    crk_new(&P, 0, 2);
    CHECK(!crk_ready(&P, 1001, 27000, 400, &w) && !crk_ready(&P, 0, 36000, 400, &w) && !crk_ready(&P, 0, -1, 400, &w));
    CHECK(!crk_ready(&P, 0, 27000, 0, &w) && !crk_ready(&P, 0, 27000, 1001, &w) && crk_ready(&P, 0, 27000, 1000, &w));
    put(&P, 1, 50, 86, CRK_ON);                 /* the place taken: the nearest free one */
    CHECK(!crk_spot_free(&P, 0, 0) && !crk_ready(&P, 0, 27000, 400, &w));
    n = crk_free_pos(&P, 0, 0);
    CHECK(n && crk_spot_free(&P, 0, n) && crk_ready(&P, n, 27000, 400, &w));
}

/* random games: every shot legal, every disc kept, the board sound; played again from the notation, the same */
static void test_random(void)
{
    static crk_game H;
    uint64_t s = 5;
    int fouls = 0, shots = 0, most = 0;
    for (int g = 0; g < 60; g++) {
        int v = g % CRK_VARIANTS, players = g & 1 ? 4 : 2;
        crk_game_new(&G, v, players);
        while (crk_now(&G)->status == CRK_PLAY) {
            const crk_pos *p = crk_now(&G);
            int pos = crk_free_pos(p, p->turn, (int)(cue_rand(&s) % 2001) - 1000), round = p->round;
            int ang = (27000 + 36000 - 9000 * crk_side(p, p->turn) + (int)(cue_rand(&s) % 5001) - 2500) % 36000;
            if (!crk_play(&G, pos, ang, 300 + (int)(cue_rand(&s) % 600), NULL)) { CHECK(0); return; }
            p = crk_now(&G);
            const crk_pos *q = p->round != round ? &G.end : p;
            if (!sound(q) || q->w.n != q->shot + 1) { CHECK(!"sound"); return; }
            int on = 0;
            for (int i = 1; i < q->w.n; i++) on += q->w.b[i].down == CRK_ON;
            if (on > most) most = on;
            fouls += p->foul != CRK_GOOD;
            shots++;
        }
        const crk_pos *p = crk_now(&G);
        CHECK(G.ply == p->rounds * p->discs * 2);
        crk_game_new(&H, v, players);
        for (int i = 0; i < G.ply; i++) {
            char m[40];
            int a, b, c, n;
            snprintf(m, sizeof m, "%d:%d:%d", G.shot[i][0], G.shot[i][1], G.shot[i][2]);
            CHECK(crk_parse(m, &a, &b, &c, &n) && crk_play(&H, a, b, c, NULL));
        }
        CHECK(!memcmp(crk_now(&G), crk_now(&H), sizeof(crk_pos)));
        while (crk_undo(&G)) { }
        CHECK(!memcmp(crk_now(&G), &H.pos[0], sizeof(crk_pos)));
    }
    CHECK(fouls > shots / 10 && fouls < shots && most >= 5);
}

int main(void)
{
    test_new();
    test_repeat();
    test_hole();
    test_open();
    test_must_touch();
    test_points();
    test_rounds();
    test_four();
    test_legal();
    test_random();
    printf("crokinole: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
