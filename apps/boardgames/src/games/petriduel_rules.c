/*
 * Petri Duel: the rules (no SDL; tested by tests/petriduel_test.c). The dishes, the notation and the rules: petriduel.h.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <string.h>

#include "games/petriduel.h"
#include "games/petriduel_starts.h"

const int8_t PETRI_STEP[6] = {1, PETRI_LINE, PETRI_LINE - 1, -1, -PETRI_LINE, -PETRI_LINE + 1};
/* measured with the game's own bots: a game lasts 20 to 30 turns, and neither side of the opening wins much more */
static const uint8_t GOAL[PETRI_DISHES] = {20, 25, 24};

int petri_goal(int dish) { return GOAL[dish < 0 || dish >= PETRI_DISHES ? 0 : dish]; }

void petri_blank(petri_pos *p, int dish)
{
    memset(p, 0, sizeof *p);
    p->dish = (uint8_t)(dish < 0 || dish >= PETRI_DISHES ? 0 : dish);
    p->won = -1;
    for (int c = 0; c < PETRI_CELLS; c++) {
        int q = PETRI_Q(c) - PETRI_RADIUS, r = PETRI_R(c) - PETRI_RADIUS, s = -q - r;
        int d = (q < 0 ? -q : q) + (r < 0 ? -r : r) + (s < 0 ? -s : s);   /* twice the steps from the middle */
        int corner = q * r * s == 0 && d == 2 * PETRI_RADIUS;   /* the round dishes have no corners */
        if (d > 2 * (p->dish ? PETRI_RADIUS : PETRI_RADIUS - 1) || corner) p->c[c] = PETRI_OUT;
        else if (p->dish == 2 && d <= 2) p->c[c] = PETRI_DISC;
    }
}

int petri_places(int dish)
{
    petri_pos p;
    petri_blank(&p, dish);
    int n = 0;
    for (int c = 0; c < PETRI_CELLS; c++) n += p.c[c] == PETRI_FREE;
    return n;
}

void petri_lay(petri_pos *p, int dish, const uint8_t s[PETRI_SOWN + 1])
{
    petri_blank(p, dish);
    for (int i = 0; i < PETRI_SOWN; i++) {
        p->c[s[i]] = PETRI_P0;
        p->c[PETRI_CELLS - 1 - s[i]] = PETRI_P1;      /* turned half round the middle */
    }
    p->c[s[PETRI_SOWN]] = PETRI_P1;
}

void petri_new(petri_game *g, int dish, int start)
{
    memset(g, 0, sizeof *g);
    dish = dish < 0 || dish >= PETRI_DISHES ? 0 : dish;
    petri_lay(&g->pos[0], dish, START[dish][start < 0 || start >= PETRI_STARTS ? 0 : start]);
}

int petri_count(const petri_pos *p, int who)
{
    int n = 0;
    for (int c = 0; c < PETRI_CELLS; c++) n += p->c[c] == PETRI_P0 + who;
    return n;
}

int petri_near(const petri_pos *p, int c, int who)
{
    int n = 0;
    for (int i = 0; i < 6; i++) {
        int v = p->c[c + PETRI_STEP[i]];
        n += who < 0 ? v == PETRI_P0 || v == PETRI_P1 : v == PETRI_P0 + who;
    }
    return n;
}

static int winner(const petri_pos *p)
{
    int a = petri_count(p, 0), b = petri_count(p, 1), goal = GOAL[p->dish];
    if (!a || !b) return a ? 0 : b ? 1 : !p->side;   /* (nobody left: who has just played had the last cell) */
    if ((a >= goal || b >= goal) && a != b) return a < b;
    return p->ply >= PETRI_LAST ? a <= b : -1;
}

int petri_make(petri_pos *p, int c, petri_pos *sown)
{
    if (!petri_can(p, c)) return 0;
    p->c[c] = (uint8_t)(PETRI_P0 + p->side);
    petri_pos was = *p;
    if (sown) *sown = was;
    for (int i = 0; i < PETRI_CELLS; i++) {
        if (was.c[i] > PETRI_P1) continue;
        int n = petri_near(&was, i, -1);
        if (was.c[i] != PETRI_FREE) {
            if (n >= PETRI_CROWD) p->c[i] = PETRI_FREE;
        } else if (n == PETRI_BIRTH) p->c[i] = petri_near(&was, i, 0) > n / 2 ? PETRI_P0 : PETRI_P1;
    }
    p->side ^= 1;
    p->ply++;
    p->won = (int8_t)winner(p);
    return 1;
}

int petri_play(petri_game *g, int c)
{
    if (g->ply >= PETRI_LAST || !petri_can(petri_now(g), c)) return 0;
    g->pos[g->ply + 1] = g->pos[g->ply];
    petri_make(&g->pos[g->ply + 1], c, NULL);
    g->move[g->ply++] = (uint8_t)c;
    return 1;
}

int petri_undo(petri_game *g)
{
    if (!g->ply) return 0;
    g->ply--;
    return 1;
}

/* ---- the notation ------------------------------------------------------------------------------------------------ */
void petri_name(const petri_pos *p, int c, char *s)
{
    int n = 1;
    for (int i = c - 1; p->c[i] != PETRI_OUT; i--) n++;
    *s++ = (char)('a' + PETRI_R(c));
    if (n > 9) *s++ = (char)('0' + n / 10);
    *s++ = (char)('0' + n % 10);
    *s = 0;
}

int petri_place(const petri_pos *p, const char *s, int *len)
{
    int r = s[0] - 'a', n = 0, i = 1;
    if (r < 0 || r >= PETRI_ROWS) return -1;
    for (; i < 3 && s[i] >= '0' && s[i] <= '9'; i++) n = 10 * n + s[i] - '0';
    if (i == 1 || n < 1 || n > PETRI_ROWS) return -1;
    int c = PETRI_AT(0, r);
    while (PETRI_R(c) == r && p->c[c] == PETRI_OUT) c++;
    c += n - 1;
    if (PETRI_R(c) != r || p->c[c] == PETRI_OUT) return -1;
    *len = i;
    return c;
}

int petri_script(petri_game *g, const char *s)
{
    while (s && *s) {
        if (*s == ' ') { s++; continue; }
        int len = 0, c = petri_place(petri_now(g), s, &len);
        if (c < 0 || (s[len] && s[len] != ' ') || !petri_play(g, c)) return 0;
        s += len;
    }
    return 1;
}
