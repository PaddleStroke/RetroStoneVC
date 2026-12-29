/*
 * Cutlass and Choose (fairshares): the rules (fairshares.h). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <string.h>

#include "games/fairshares.h"

/* two more than the rounds take (three in the long game): with more left in the sack, dividing, which knows the shut
 * one, was worth more than choosing; with fewer, less */
static const uint8_t COUNT[FS_VARIANTS][FS_TYPES] = {
    /* coin bar crown  pearl  map map  sun moon star  parrot skull */
    {3, 2, 1, 5, 2, 2, 2, 2, 2, 3, 2},
    {4, 3, 1, 6, 3, 3, 3, 3, 3, 5, 4},
    {6, 5, 1, 7, 4, 4, 4, 4, 4, 5, 7},
};
static const uint8_t ROUNDS[FS_VARIANTS] = {4, 6, 8};

const uint8_t *fs_counts(int v) { return COUNT[v]; }
int fs_rounds(int v) { return ROUNDS[v]; }

int fs_kind(int type)
{
    static const uint8_t K[FS_TYPES] = {FK_GOLD, FK_GOLD, FK_GOLD, FK_PEARLS, FK_MAPS, FK_MAPS, FK_MEDALS, FK_MEDALS,
                                        FK_MEDALS, FK_PARROTS, FK_SKULLS};
    return type < FS_TYPES ? K[type] : -1;
}

static uint32_t next(uint32_t *s)               /* splitmix32 */
{
    uint32_t z = *s += 0x9e3779b9u;
    z = (z ^ z >> 16) * 0x85ebca6bu;
    z = (z ^ z >> 13) * 0xc2b2ae35u;
    return z ^ z >> 16;
}

void fs_new(fs_game *g, int variant, uint32_t seed)
{
    memset(g, 0, sizeof *g);
    g->variant = (uint8_t)(variant >= 0 && variant < FS_VARIANTS ? variant : FS_USUAL);
    g->rounds = ROUNDS[g->variant];
    for (int t = 0; t < FS_TYPES; t++)
        for (int i = 0; i < COUNT[g->variant][t]; i++) g->sack[g->n++] = (uint8_t)t;
    for (int i = g->n - 1; i > 0; i--) {
        int j = (int)(next(&seed) % (uint32_t)(i + 1));
        uint8_t t = g->sack[i];
        g->sack[i] = g->sack[j], g->sack[j] = t;
    }
}

int fs_turn(const fs_game *g) { return g->over ? -1 : g->cut ? !fs_divider(g) : fs_divider(g); }

/* ---- points --------------------------------------------------------------------------------------------------------- */
int fs_worth(const uint8_t has[2][FS_TYPES], int q, int kind)
{
    static const int8_t MEDAL[4] = {0, 1, 3, 10};
    const uint8_t *h = has[q];
    int s = 0;
    switch (kind) {
    case FK_GOLD: return 2 * h[FS_COIN] + 4 * h[FS_BAR] + 9 * h[FS_CROWN];
    case FK_PEARLS: return h[FS_PEARL] * h[FS_PEARL];
    case FK_MAPS: return FS_MAP * (h[FS_MAPL] < h[FS_MAPR] ? h[FS_MAPL] : h[FS_MAPR]);
    case FK_MEDALS:                             /* set by set */
        for (int i = 0; i < FS_SACK; i++) {
            int n = (h[FS_SUN] > i) + (h[FS_MOON] > i) + (h[FS_STAR] > i);
            if (!n) break;
            s += MEDAL[n];
        }
        return s;
    case FK_PARROTS: return h[FS_PARROT] > has[!q][FS_PARROT] ? FS_PARROTS : 0;
    case FK_SKULLS: return h[FS_SKULL] & 1 ? FS_CURSE : 0;
    }
    return 0;
}

int fs_score(const uint8_t has[2][FS_TYPES], int q)
{
    int s = 0;
    for (int k = 0; k < FK_KINDS; k++) s += fs_worth(has, q, k);
    return s;
}

void fs_share(uint8_t has[2][FS_TYPES], const uint8_t *six, int piles, int taker, int pick, int known)
{
    for (int i = 0; i < FS_SIX; i++)
        if (six[i] < FS_TYPES && (known || i < FS_SIX - 1)) has[(piles >> i & 1) == pick ? taker : !taker][six[i]]++;
}

/* ---- a round -------------------------------------------------------------------------------------------------------- */
int fs_cut(fs_game *g, int piles)
{
    if (g->over || g->cut || piles <= 0 || piles >= FS_ALL) return 0;
    g->piles = (uint8_t)piles;
    g->cut = 1;
    return 1;
}

int fs_pick(fs_game *g, int pile)
{
    if (g->over || !g->cut || pile < 0 || pile > 1) return 0;
    fs_share(g->has, fs_six(g, g->round), g->piles, !fs_divider(g), pile, 1);
    g->cuts[g->round] = g->piles;
    g->picks[g->round] = (uint8_t)pile;
    g->round++;
    g->cut = g->piles = 0;
    if (g->round == g->rounds) {
        g->over = fs_score(g->has, 0) >= fs_score(g->has, 1) ? 1 : 2;   /* (level: who divided first) */
    }
    return 1;
}

/* ---- what a seat knows ---------------------------------------------------------------------------------------------- */
void fs_view(const fs_game *g, int seat, fs_game *v)
{
    *v = *g;
    int seen = g->round * FS_SIX + (g->over ? 0 : FS_SIX);
    if (!g->over && seat != fs_divider(g)) v->sack[seen - 1] = FS_BOX;
    for (int i = seen; i < g->n; i++) v->sack[i] = FS_BOX;
}

void fs_unseen(const fs_game *v, uint8_t *count)
{
    memcpy(count, COUNT[v->variant], FS_TYPES);
    for (int i = 0; i < v->n; i++)
        if (v->sack[i] < FS_TYPES) count[v->sack[i]]--;
}

/* ---- the notation --------------------------------------------------------------------------------------------------- */
int fs_script(fs_game *g, const char *s)
{
    for (;;) {
        while (*s == ' ') s++;
        if (!*s) return 1;
        int q = *s++ - 'a', n = 0, d[FS_SIX] = {0};
        while (*s && *s != ' ') {
            if (n == FS_SIX || (*s != '1' && *s != '2')) return 0;
            d[n++] = *s++ - '1';
        }
        if (q != fs_turn(g) || n != (g->cut ? 1 : FS_SIX)) return 0;
        if (g->cut) {
            if (!fs_pick(g, d[0])) return 0;
            continue;
        }
        int piles = 0;
        for (int i = 0; i < FS_SIX; i++) piles |= d[i] << i;
        if (!fs_cut(g, piles)) return 0;
    }
}

int fs_moves(const fs_game *g) { return 2 * g->round + g->cut; }

void fs_write(const fs_game *g, int i, char *s)
{
    int r = i / 2, piles = r < g->round ? g->cuts[r] : g->piles;
    *s++ = (char)('a' + ((r ^ i) & 1));
    if (i & 1) *s++ = (char)('1' + g->picks[r]);
    else
        for (int k = 0; k < FS_SIX; k++) *s++ = (char)('1' + (piles >> k & 1));
    *s = 0;
}
