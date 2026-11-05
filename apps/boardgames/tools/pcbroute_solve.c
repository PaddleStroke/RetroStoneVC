/*
 * Trace Route's solver: the level designer's instrument (it checks levels, it does not make them). Given a level
 * (pcbroute.h's text), it finds the best routing it can and measures how a naive player fares.
 * - Each net is routed by an exact Steiner tree (Dreyfus-Wagner over the (layer, cell) graph; A* for a net of two
 *   pads) given the copper already laid, every rule honoured (keepouts, other nets' copper, the X of two diagonals,
 *   the thick nets' clearance, vias through every layer, SMD pads on their layer). Pieces 10 / 14, a via 40.
 * - The bound: each net routed alone (the other nets' pads only): their sum. A best equal to it is proven optimal (a
 *   tree sharing a via between two branches aside); the gap above it is what the nets cost each other.
 * - The naive player: the nets one by one, each by its shortest way given those already laid, in the text's order
 *   (a, b, c...), then in every order (up to 7 nets; else a sample): how many orders solve, how many reach the best.
 * - The search for the best: those orders, each improved by rip-up and reroute (one net, two nets in both orders, a
 *   failed net with every net in its way); then a large neighbourhood search, annealed: a net and the nets near it
 *   (across its lone route, round its pads) ripped up and rerouted in a random order; restarts when it goes stale,
 *   by negotiated congestion (PathFinder: every net routed again and again paying for the cells others use, the cells
 *   fought over dearer each round, till none clash) or by orders with the other nets' lone routes as a price, till
 *   the time is up (or the bound is met). It is a search, not a proof: on a dense board two runs (-s) may differ by a
 *   few per cent at 10 s; give the par a minute (-t 60) and a few seeds.
 * - Distinct best routings: the different coppers found at the best cost (a rough count: equal-length staircases
 *   count apart). Tightness: the copper's share of the free cell-layers. Per net: alone, and in the best (its detour).
 * Usage (build in WSL from the repository's root):
 *   gcc -O2 -Iapps/boardgames/src -o /tmp/pcbsolve apps/boardgames/tools/pcbroute_solve.c -lm
 *   /tmp/pcbsolve [-t seconds] [-s seed] [-p] [-q] "L1 P60|......|.a..a.|..."    a level as text
 *   /tmp/pcbsolve [options] -f level.txt                                        a level in a file (newlines ok)
 *   /tmp/pcbsolve [options] -l 12                                               level 12 of pcbroute_levels.h
 *                                                                               (its stored solution replayed too)
 *   /tmp/pcbsolve [options] -a                                                  every level: a table
 *   -t: the search's time a level (seconds, default 10; -a: 3), -s: the seed, -p: draw the best's layers,
 *   -q: no script. Prints: the bound, the best (cost, length, vias, the script: pcbroute.h's notation, replayed and
 *   checked here), the naive player's numbers, the distinct best routings, the tightness, the nets' detours.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <time.h>

#include "games/pcbroute_rules.c"

#define INF 0x3fffffff
#define NV (PCB_LAYERS * PCB_CELLS)
#define SCRIPT 32768
#define HASHES 4096

static pcb_board B;
static int N, V, NL;
static pcb_copper bare;                         /* the pads alone */
static int padat[PCB_CELLS], nxt[PCB_CELLS][8], corner[PCB_CELLS][8], cdir[8];
static uint64_t rng = 88172645463325252ull;

static unsigned rnd(void)
{
    rng ^= rng << 13;
    rng ^= rng >> 7;
    rng ^= rng << 17;
    return (unsigned)(rng >> 11);
}

static double now(void) { return (double)clock() / CLOCKS_PER_SEC; }

static void setup(void)
{
    N = B.w * B.h;
    NL = B.layers;
    V = NL * N;
    pads_copper(&B, &bare);
    for (int i = 0; i < N; i++) {
        padat[i] = pcb_pad_at(&B, i);
        for (int d = 0; d < 8; d++) {
            nxt[i][d] = pcb_next(&B, i, d);
            corner[i][d] = nxt[i][d] < 0 ? -1 : i % B.w + DX[d] + i / B.w * B.w;   /* (x + dx, y) */
        }
    }
    for (int d = 0; d < 8; d++) cdir[d] = way_of(-DX[d], DY[d]);
}

/* ---- one net: its graph given the copper laid ------------------------------------------------------------------- */
static uint8_t okn[NV], viaok[PCB_CELLS], thpad[PCB_CELLS];
static const pcb_copper *CU;
static int NET;
static const int *PEN;
/* negotiated congestion (soft mode): the other nets' copper is a price, not a wall: occ (nets there), occt (thick
 * nets there), dg (diagonals "\" [0] and "/" [1] by their corner's top left cell), hist (the history's price) */
static int SOFT, PRES, occ[NV], occt[NV], dg[NV][2], hist[NV], ncost[NV], viapen[PCB_CELLS];

static void prepare(const pcb_copper *c, int net, const int *pen)
{
    CU = c, NET = net, PEN = pen;
    for (int l = 0; l < NL; l++)
        for (int i = 0; i < N; i++) {
            int o = c->cu[l][i];
            okn[l * N + i] = !(B.keep[i] >> l & 1) && (o == net + 1 || (!o && clear_ok(&B, c, net, l, i)));
        }
    for (int i = 0; i < N; i++) {
        int p = padat[i];
        thpad[i] = p >= 0 && B.pad[p].net == net && B.pad[p].kind == PCB_PAD_TH;
        int ok = NL > 1 && p < 0;
        for (int l = 0; ok && l < NL; l++)
            ok = !(B.keep[i] >> l & 1) && !c->cu[l][i] && clear_ok(&B, c, net, l, i);
        viaok[i] = (uint8_t)ok;
    }
}

static int expand(int v, int *to, int *w)
{
    int l = v / N, a = v % N, n = 0;
    for (int d = 0; d < 8; d++) {
        int t = nxt[a][d];
        if (t < 0 || !okn[l * N + t]) continue;
        if (d & 1) {
            int c1 = corner[a][d], m = CU->cu[l][c1];
            if (m && m != NET + 1 && (CU->link[l][c1] >> cdir[d] & 1)) continue;
        }
        to[n] = l * N + t;
        w[n] = (d & 1 ? 14 : 10) + (PEN ? PEN[l * N + t] : 0);
        if (SOFT && (d & 1)) {                  /* the other diagonal of that corner, other nets' */
            int x = a % B.w, y = a / B.w, cx = DX[d] < 0 ? x - 1 : x, cy = DY[d] < 0 ? y - 1 : y;
            w[n] += PRES * dg[l * N + cx + cy * B.w][DX[d] == DY[d]];
        }
        n++;
    }
    if (thpad[a] || viaok[a])
        for (int l2 = 0; l2 < NL; l2++)
            if (l2 != l && okn[l2 * N + a])
                to[n] = l2 * N + a, w[n++] = thpad[a] ? 0 : PCB_VIA_COST + (SOFT ? viapen[a] : 0);
    return n;
}

/* ---- Dijkstra, A* --------------------------------------------------------------------------------------------- */
/* a bucket queue (the weights are small integers, the keys never go down): buckets by key, circular, emptied by a
 * stamp; the entries in a pool */
#define NB (1 << 16)
#define POOL (1 << 18)
static int bhead[NB], bstamp[NB], enext[POOL], ev[POOL], stamp, bcur, bcount, en;

static void qinit(void)
{
    stamp++;
    bcount = en = 0;
    bcur = INF;
}

static void hpush(int k, int v)
{
    if (en >= POOL) return;
    int b = k & (NB - 1);
    if (bstamp[b] != stamp) bstamp[b] = stamp, bhead[b] = -1;
    ev[en] = v, enext[en] = bhead[b], bhead[b] = en++;
    bcount++;
    if (k < bcur) bcur = k;
}

static int hpop(int *v)
{
    for (;; bcur++) {
        int b = bcur & (NB - 1);
        if (bstamp[b] == stamp && bhead[b] >= 0) {
            int e = bhead[b];
            bhead[b] = enext[e];
            bcount--;
            *v = ev[e];
            return bcur;
        }
    }
}

static int octile(int a, int b)
{
    int dx = abs(a % B.w - b % B.w), dy = abs(a / B.w - b / B.w);
    return dx > dy ? 10 * dx + 4 * dy : 10 * dy + 4 * dx;
}

/* dist preset (INF elsewhere); goal >= 0: A* to it, stops there */
static void dijkstra(int *dist, int *par, int goal)
{
    int to[16], w[16];
    qinit();
    for (int v = 0; v < V; v++)
        if (dist[v] < INF) hpush(dist[v] + (goal >= 0 ? octile(v % N, goal % N) : 0), v);
    while (bcount) {
        int v, k = hpop(&v);
        int h = goal >= 0 ? octile(v % N, goal % N) : 0;
        if (k - h > dist[v]) continue;
        if (v == goal) return;
        int n = expand(v, to, w);
        for (int i = 0; i < n; i++)
            if (dist[v] + w[i] < dist[to[i]]) {
                dist[to[i]] = dist[v] + w[i];
                par[to[i]] = v;
                hpush(dist[to[i]] + (goal >= 0 ? octile(to[i] % N, goal % N) : 0), to[i]);
            }
    }
}

static void lay_edge(pcb_copper *c, int net, int u, int v)
{
    int a = u % N, t = v % N;
    if (a == t) {
        if (!thpad[a] && !c->via[a]) {
            c->via[a] = (uint8_t)(net + 1);
            for (int l = 0; l < NL; l++) c->cu[l][a] = (uint8_t)(net + 1);
        }
        return;
    }
    int l = u / N, way = pcb_way(&B, a, t);
    if (!(c->link[l][a] >> way & 1)) lay(&B, c, net, l, a, way);
}

static int dp[1 << PCB_NETPADS][NV], dpar[1 << PCB_NETPADS][NV];

static void build(pcb_copper *c, int net, int mask, int v)
{
    for (;;) {
        int p = dpar[mask][v];
        if (p == -1) return;
        if (p <= -2) {
            int s = -p - 2;
            build(c, net, s, v);
            mask ^= s;
            continue;
        }
        lay_edge(c, net, p, v);
        v = p;
    }
}

static int pad_v(int i) { return (B.pad[i].kind == PCB_PAD_BOTTOM ? NL - 1 : 0) * N + B.pad[i].x + B.pad[i].y * B.w; }

/* route net (no copper of its own but its pads) on c: 1 laid */
static int route_net(pcb_copper *c, int net, const int *pen)
{
    int T[PCB_NETPADS], k = 0;
    for (int i = 0; i < B.npads; i++)
        if (B.pad[i].net == net) T[k++] = pad_v(i);
    prepare(c, net, pen);
    if (k == 2) {
        for (int v = 0; v < V; v++) dp[3][v] = INF, dpar[3][v] = -1;
        dp[3][T[0]] = 0;
        dijkstra(dp[3], dpar[3], T[1]);
        if (dp[3][T[1]] >= INF) return 0;
        build(c, net, 3, T[1]);
        return 1;
    }
    int full = (1 << k) - 1;
    for (int m = 1; m <= full; m++)
        for (int v = 0; v < V; v++) dp[m][v] = INF, dpar[m][v] = -1;
    for (int i = 0; i < k; i++) dp[1 << i][T[i]] = 0;
    for (int m = 1; m <= full; m++) {
        if (m & (m - 1))
            for (int s = (m - 1) & m; s > 0; s = (s - 1) & m) {
                if (s < (m ^ s)) continue;
                for (int v = 0; v < V; v++)
                    if (dp[s][v] < INF && dp[m ^ s][v] < INF && dp[s][v] + dp[m ^ s][v] < dp[m][v])
                        dp[m][v] = dp[s][v] + dp[m ^ s][v], dpar[m][v] = -2 - s;
            }
        dijkstra(dp[m], dpar[m], -1);
    }
    if (dp[full][T[0]] >= INF) return 0;
    build(c, net, full, T[0]);
    return 1;
}

static void rip_cu_net(pcb_copper *c, int net)
{
    for (int l = 0; l < NL; l++)
        for (int i = 0; i < N; i++)
            if (c->cu[l][i] == net + 1) c->cu[l][i] = bare.cu[l][i], c->link[l][i] = 0;
    for (int i = 0; i < N; i++)
        if (c->via[i] == net + 1) c->via[i] = 0;
}

/* ---- a whole routing ------------------------------------------------------------------------------------------ */
typedef struct {
    pcb_copper c;
    int fails, cost, len, vias;
} sol;

static long key(const sol *s) { return (long)s->fails * 1000000 + s->cost; }

static void eval(sol *s)
{
    s->len = pcb_length_cu(&B, &s->c);
    s->vias = 0;
    for (int i = 0; i < N; i++) s->vias += s->c.via[i] != 0;
    s->cost = s->len + PCB_VIA_COST * s->vias;
    s->fails = 0;
    for (int n = 0; n < B.nnets; n++) s->fails += !joined_cu(&B, &s->c, n);
}

static int net_cost(const pcb_copper *c, int net)
{
    int len = 0;
    for (int l = 0; l < NL; l++)
        for (int i = 0; i < N; i++)
            if (c->cu[l][i] == net + 1)
                for (int d = 0; d < 4; d++)
                    if (c->link[l][i] >> d & 1) len += d & 1 ? 14 : 10;
    for (int i = 0; i < N; i++) len += c->via[i] == net + 1 ? PCB_VIA_COST : 0;
    return len;
}

static uint64_t hash_cu(const pcb_copper *c)
{
    uint64_t h = 1469598103934665603ull;
    for (int l = 0; l < NL; l++)
        for (int i = 0; i < N; i++) h = (h ^ (uint64_t)(c->link[l][i] * 31 + c->cu[l][i])) * 1099511628211ull;
    for (int i = 0; i < N; i++) h = (h ^ c->via[i]) * 1099511628211ull;
    return h;
}

static int alone[PCB_NETS], use[NV];
static uint8_t alone_use[PCB_NETS][NV];
static int pen[NV], noise[NV];

/* the nets in that order; pw: the other nets' lone routes weigh pw a cell; noisy: the noise too */
static void route_order(sol *s, const int *ord, int pw, int noisy)
{
    s->c = bare;
    for (int i = 0; i < B.nnets; i++) {
        int n = ord[i];
        const int *p = NULL;
        if (pw || noisy) {
            for (int v = 0; v < V; v++) pen[v] = pw * (use[v] - alone_use[n][v]) + (noisy ? noise[v] : 0);
            p = pen;
        }
        route_net(&s->c, n, p);
    }
    eval(s);
}

static int touches(const pcb_copper *c, int m, int n)   /* net m's copper on or beside net n's lone route */
{
    for (int v = 0; v < V; v++) {
        if (!alone_use[n][v]) continue;
        int l = v / N, a = v % N;
        if (c->cu[l][a] == m + 1) return 1;
        for (int d = 0; d < 8; d += 2)
            if (nxt[a][d] >= 0 && c->cu[l][nxt[a][d]] == m + 1) return 1;
    }
    return 0;
}

static void shuffle(int *a, int n)
{
    for (int i = n - 1; i > 0; i--) {
        int j = (int)(rnd() % (unsigned)(i + 1)), t = a[i];
        a[i] = a[j], a[j] = t;
    }
}

/* rip-up and reroute until nothing betters it */
static void improve(sol *s, double deadline)
{
    static sol t;
    int ord[PCB_NETS] = {0}, nn = B.nnets;
    for (int i = 0; i < nn; i++) ord[i] = i;
    for (int better = 1; better && now() < deadline;) {
        better = 0;
        shuffle(ord, nn);
        for (int i = 0; i < nn; i++) {             /* one net */
            t = *s;
            rip_cu_net(&t.c, ord[i]);
            route_net(&t.c, ord[i], NULL);
            eval(&t);
            if (key(&t) < key(s)) *s = t, better = 1;
        }
        if (better) continue;
        for (int i = 0; i < nn && !better && now() < deadline; i++)   /* a failed net, and all in its way */
            if (!joined_cu(&B, &s->c, ord[i])) {
                int f = ord[i], rest[PCB_NETS], nr = 0;
                for (int m = 0; m < nn; m++)
                    if (m != f && touches(&s->c, m, f)) rest[nr++] = m;
                for (int tries = 0; tries < 6; tries++) {
                    t = *s;
                    rip_cu_net(&t.c, f);
                    for (int j = 0; j < nr; j++) rip_cu_net(&t.c, rest[j]);
                    shuffle(rest, nr);
                    route_net(&t.c, f, NULL);
                    for (int j = 0; j < nr; j++) route_net(&t.c, rest[j], NULL);
                    eval(&t);
                    if (key(&t) < key(s)) {
                        *s = t, better = 1;
                        break;
                    }
                }
            }
        for (int i = 0; i < nn && !better && now() < deadline; i++)   /* two nets, both orders */
            for (int j = i + 1; j < nn && !better; j++)
                for (int o = 0; o < 2 && !better; o++) {
                    int a = o ? ord[j] : ord[i], b = o ? ord[i] : ord[j];
                    t = *s;
                    rip_cu_net(&t.c, a);
                    rip_cu_net(&t.c, b);
                    route_net(&t.c, a, NULL);
                    route_net(&t.c, b, NULL);
                    eval(&t);
                    if (key(&t) < key(s)) *s = t, better = 1;
                }
    }
}

/* one step of the large neighbourhood search: a net and the nets near it (its pads' box and 2 cells round) ripped
 * up, rerouted in a random order (now and then with noise), each net then rerouted alone once; kept if not worse,
 * or worse by d with the chance exp(-d / temp) */
static void lns_step(sol *cur, double temp)
{
    static sol t;
    int nn = B.nnets, seed = (int)(rnd() % (unsigned)nn), x0 = 99, y0 = 99, x1 = -1, y1 = -1;
    for (int i = 0; i < B.npads; i++)
        if (B.pad[i].net == seed) {
            int x = B.pad[i].x, y = B.pad[i].y;
            x0 = x < x0 ? x : x0, x1 = x > x1 ? x : x1, y0 = y < y0 ? y : y0, y1 = y > y1 ? y : y1;
        }
    x0 -= 2, y0 -= 2, x1 += 2, y1 += 2;
    int near[PCB_NETS], nr = 0;
    uint8_t in[PCB_NETS] = {0};
    for (int l = 0; l < NL; l++)
        for (int y = y0 < 0 ? 0 : y0; y <= y1 && y < B.h; y++)
            for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < B.w; x++) {
                int m = cur->c.cu[l][x + y * B.w] - 1;
                if (m >= 0 && m != seed && !in[m]) in[m] = 1, near[nr++] = m;
            }
    shuffle(near, nr);
    int lead = 0;                               /* the nets across the seed's lone route first */
    for (int i = 0; i < nr; i++)
        if (touches(&cur->c, near[i], seed)) {
            int x = near[i];
            near[i] = near[lead], near[lead++] = x;
        }
    if (rnd() % 2)
        for (int m = 0; m < nn; m++)
            if (m != seed && !in[m] && touches(&cur->c, m, seed)) in[m] = 1, near[nr++] = near[lead], near[lead++] = m;
    int cap = 2 + (int)(rnd() % 5);
    if (nr > cap) nr = cap;
    near[nr++] = seed;
    shuffle(near, nr);
    t = *cur;
    for (int i = 0; i < nr; i++) rip_cu_net(&t.c, near[i]);
    int noisy = rnd() % 4 == 0;
    if (noisy)
        for (int v = 0; v < V; v++) noise[v] = rnd() % 3 ? 0 : (int)(rnd() % 16);
    for (int i = 0; i < nr; i++) route_net(&t.c, near[i], noisy ? noise : NULL);
    if (noisy)
        for (int i = 0; i < nr; i++) {
            static sol u;
            u = t;
            rip_cu_net(&u.c, near[i]);
            route_net(&u.c, near[i], NULL);
            eval(&u);
            eval(&t);
            if (key(&u) <= key(&t)) t = u;
        }
    eval(&t);
    long d = key(&t) - key(cur);
    if (d <= 0 || (temp > 0.5 && d < 1000000 && (double)(rnd() % 100000) / 100000.0 < exp(-(double)d / temp)))
        *cur = t;
}

/* ---- the script ----------------------------------------------------------------------------------------------- */
static void put(char *out, const char *fmt, const char *a, int l, int net)
{
    size_t n = strlen(out);
    if (n + 64 >= SCRIPT) return;
    if (fmt[0] == 'v') snprintf(out + n, SCRIPT - n, "%sv%d:%s", n ? " " : "", l, a);
    else if (fmt[0] == 's') snprintf(out + n, SCRIPT - n, "%s%d:%c:%s", n ? " " : "", l, 'a' + net, a);
    else snprintf(out + n, SCRIPT - n, "-%s", a);
}

static void script_of(const pcb_copper *c, char *out)
{
    static uint8_t used[PCB_LAYERS][PCB_CELLS], reached[NV], viad[PCB_CELLS];
    static int stack[NV * 2];
    char nm[4];
    out[0] = 0;
    memcpy(used, c->link, sizeof used);
    memset(reached, 0, sizeof reached);
    memset(viad, 0, sizeof viad);
    for (int net = 0; net < B.nnets; net++) {
        int sp = 0;
        for (int i = 0; i < B.npads; i++)
            if (B.pad[i].net == net && !reached[pad_v(i)]) {
                reached[pad_v(i)] = 1;
                stack[sp++] = pad_v(i);
                break;
            }
        while (sp) {
            int v = stack[--sp], l = v / N, a = v % N, p = padat[a];
            int th = p >= 0 && B.pad[p].net == net && B.pad[p].kind == PCB_PAD_TH;
            if (th || c->via[a] == net + 1)
                for (int l2 = 0; l2 < NL; l2++)
                    if (c->cu[l2][a] == net + 1 && !reached[l2 * N + a]) {
                        if (!th && !viad[a]) {
                            pcb_cell_name(&B, a, nm);
                            put(out, "v", nm, l, net);
                            viad[a] = 1;
                        }
                        reached[l2 * N + a] = 1;
                        stack[sp++] = l2 * N + a;
                    }
            while (used[l][a]) {
                pcb_cell_name(&B, a, nm);
                put(out, "s", nm, l, net);
                for (int cur = a;;) {
                    int d = first_way(used[l][cur]);
                    if (d < 0) break;
                    int t = nxt[cur][d];
                    used[l][cur] &= (uint8_t)~(1 << d);
                    used[l][t] &= (uint8_t)~(1 << ((d + 4) & 7));
                    pcb_cell_name(&B, t, nm);
                    put(out, "-", nm, l, net);
                    if (!reached[l * N + t]) reached[l * N + t] = 1, stack[sp++] = l * N + t;
                    cur = t;
                }
            }
        }
    }
}

static void draw(const pcb_copper *c)
{
    for (int l = 0; l < NL; l++) {
        printf("  layer %d%s\n", l, l == 0 ? " (top)" : l == NL - 1 ? " (bottom)" : "");
        for (int y = 0; y < B.h; y++) {
            printf("    ");
            for (int x = 0; x < B.w; x++) {
                int i = x + y * B.w, p = padat[i], ch = '.';
                if (B.keep[i] >> l & 1) ch = '#';
                else if (p >= 0 && pcb_pad_on(&B, p, l)) ch = 'A' + B.pad[p].net;
                else if (c->via[i]) ch = '*';
                else if (c->cu[l][i]) ch = 'a' + c->cu[l][i] - 1;
                putchar(ch);
            }
            putchar('\n');
        }
    }
}

/* ---- negotiated congestion (PathFinder) ------------------------------------------------------------------------ */
static pcb_copper sc[PCB_NETS];                 /* each net's copper (and every pad) */

static void soft_mark(int n, int s)
{
    int th = B.width[n] == PCB_THICK;
    for (int l = 0; l < NL; l++)
        for (int i = 0; i < N; i++) {
            int v = l * N + i;
            if (sc[n].cu[l][i] == n + 1 && bare.cu[l][i] != n + 1) occ[v] += s, occt[v] += th ? s : 0;
            uint8_t m = sc[n].link[l][i];
            if (m >> PCB_SE & 1) dg[v][0] += s;
            if (m >> PCB_SW & 1) dg[v - 1][1] += s;
        }
}

static void soft_prices(int n)
{
    int th = B.width[n] == PCB_THICK;
    for (int l = 0; l < NL; l++)
        for (int i = 0; i < N; i++) {
            int v = l * N + i, k = occ[v];
            for (int d = 0; d < 8; d += 2)
                if (nxt[i][d] >= 0) k += th ? occ[l * N + nxt[i][d]] : occt[l * N + nxt[i][d]];
            ncost[v] = hist[v] + PRES * k;
        }
    for (int i = 0; i < N; i++) {
        viapen[i] = 0;
        for (int l = 0; l < NL; l++) viapen[i] += ncost[l * N + i];
    }
}

/* the nets routed again and again in that order, each paying for the others' copper, the price rising and the
 * cells fought over dearer each time, till no two nets clash: 1 and the routing in s (checked by replaying it) */
static int pathfinder(sol *s, const int *ord, int iters)
{
    static char buf[SCRIPT];
    static pcb_game g;
    memset(occ, 0, sizeof occ);
    memset(occt, 0, sizeof occt);
    memset(dg, 0, sizeof dg);
    memset(hist, 0, sizeof hist);
    for (int n = 0; n < B.nnets; n++) sc[n] = bare;
    PRES = 3;
    for (int it = 0; it < iters; it++) {
        for (int i = 0; i < B.nnets; i++) {
            int n = ord[i];
            soft_mark(n, -1);
            sc[n] = bare;
            soft_prices(n);
            SOFT = 1;
            route_net(&sc[n], n, ncost);
            SOFT = 0;
            soft_mark(n, 1);
        }
        int clash = 0;
        for (int n = 0; n < B.nnets; n++) {
            int th = B.width[n] == PCB_THICK;
            for (int l = 0; l < NL; l++)
                for (int i = 0; i < N; i++) {
                    int v = l * N + i, bad = 0;
                    if (sc[n].cu[l][i] != n + 1 || bare.cu[l][i] == n + 1) continue;
                    bad = occ[v] > 1 || (dg[v][0] && dg[v][1]);
                    for (int d = 0; d < 8 && !bad; d += 2) {
                        int q = nxt[i][d];
                        if (q < 0) continue;
                        int own = sc[n].cu[l][q] == n + 1 && bare.cu[l][q] != n + 1;
                        bad = th ? occ[l * N + q] - own > 0 : occt[l * N + q] > 0;
                    }
                    if (bad) hist[v] += 4, clash++;
                }
        }
        if (!clash) {
            s->c = bare;
            for (int n = 0; n < B.nnets; n++)
                for (int l = 0; l < NL; l++)
                    for (int i = 0; i < N; i++) {
                        if (sc[n].cu[l][i] == n + 1) s->c.cu[l][i] = (uint8_t)(n + 1);
                        s->c.link[l][i] |= sc[n].link[l][i];
                        if (sc[n].via[i] == n + 1) s->c.via[i] = (uint8_t)(n + 1);
                    }
            eval(s);
            script_of(&s->c, buf);
            g.b = B;
            pcb_begin(&g);
            return pcb_script(&g, buf) && g.cost == s->cost;
        }
        PRES = PRES * 3 / 2 + 1;
        if (PRES > 400) PRES = 400;
    }
    return 0;
}

/* ---- one level ------------------------------------------------------------------------------------------------ */
typedef struct {
    int ok, nets, bound, best, best_vias, greedy, greedy_solves, orders, solving, atbest, within, distinct;
    double tight;
} report;

static int next_perm(int *a, int n)
{
    int i = n - 2;
    while (i >= 0 && a[i] >= a[i + 1]) i--;
    if (i < 0) return 0;
    int j = n - 1;
    while (a[j] <= a[i]) j--;
    int t = a[i];
    a[i] = a[j], a[j] = t;
    for (int x = i + 1, y = n - 1; x < y; x++, y--) t = a[x], a[x] = a[y], a[y] = t;
    return 1;
}

static uint64_t hashes[HASHES];
static int nhash;

static void note_best(const sol *s, sol *best)
{
    if (s->fails) {
        if (key(s) < key(best)) *best = *s;
        return;
    }
    if (key(s) < key(best)) {
        *best = *s;
        nhash = 0;
    }
    if (s->cost != best->cost || best->fails) return;
    uint64_t h = hash_cu(&s->c);
    for (int i = 0; i < nhash; i++)
        if (hashes[i] == h) return;
    if (nhash < HASHES) hashes[nhash++] = h;
}

static int solve(const char *text, double secs, int verbose, int pic, int quiet, report *r)
{
    static sol best, s;
    static int costs[5040 * 2];
    static char script[SCRIPT];
    memset(r, 0, sizeof *r);
    if (!pcb_parse(&B, text)) {
        if (verbose) printf("not a level: %s\n", text);
        return 0;
    }
    setup();
    double t0 = now(), deadline = t0 + secs;
    r->nets = B.nnets;
    /* the bound: each net alone */
    memset(use, 0, sizeof use);
    for (int n = 0; n < B.nnets; n++) {
        s.c = bare;
        if (!route_net(&s.c, n, NULL)) {
            if (verbose) printf("net %c cannot be routed even alone: no solution\n", 'a' + n);
            return 0;
        }
        alone[n] = net_cost(&s.c, n);
        r->bound += alone[n];
        for (int v = 0; v < V; v++) {
            alone_use[n][v] = s.c.cu[v / N][v % N] == n + 1;
            use[v] += alone_use[n][v];
        }
    }
    best.fails = INF;
    nhash = 0;
    /* the naive player: the text's order, then every order (or a sample) */
    int ord[PCB_NETS] = {0}, nn = B.nnets;
    for (int i = 0; i < nn; i++) ord[i] = i;
    route_order(&s, ord, 0, 0);
    r->greedy = s.fails ? -1 : s.cost;
    r->greedy_solves = !s.fails;
    note_best(&s, &best);
    int all = nn <= 7, cap = all ? 5040 * 2 : 3000;
    double phase = t0 + secs * 0.25;
    for (int more = 1; more && r->orders < cap && now() < phase;) {
        if (!all) shuffle(ord, nn);
        route_order(&s, ord, 0, 0);
        costs[r->orders++] = s.fails ? -1 : s.cost;
        note_best(&s, &best);
        if (all) more = next_perm(ord, nn);
    }
    /* the search: restarts improved by rip-up and reroute */
    if (!best.fails) improve(&best, deadline);
    else {
        s = best;
        improve(&s, deadline);
        note_best(&s, &best);
    }
    note_best(&best, &best);
    /* then: a cluster of nearby nets ripped up and rerouted (annealed), now and then a fresh restart */
    static sol cur;
    long steps = 0;
    int pfn = 0, pfok = 0;
    cur = best;
    double t1 = now();
    long stale = 0;
    for (int round = 0; now() < deadline && (best.fails || best.cost > r->bound); round++) {
        if (round == 0 || stale > 400 + 40 * nn) {
            stale = 0;
            shuffle(ord, nn);
            if (pfn++ % 2 == 0) {               /* negotiated congestion */
                static sol p;
                if (pathfinder(&p, ord, 40)) {
                    pfok++;
                    improve(&p, deadline);
                    note_best(&p, &best);
                    if (key(&p) <= key(&best) + 200 || rnd() % 2) cur = p;
                }
                continue;
            }
            int pw = (int[]){0, 5, 15, 40}[round & 3], noisy = round & 4;
            if (noisy)
                for (int v = 0; v < V; v++) noise[v] = rnd() % 4 ? 0 : (int)(rnd() % 12);
            route_order(&cur, ord, pw, noisy);
            improve(&cur, deadline);
            if (key(&cur) > key(&best) + 200 && rnd() % 2) cur = best;
        }
        double temp = 60.0 * (1.0 - (now() - t1) / (deadline - t1 + 1e-9));
        long before = key(&best);
        lns_step(&cur, temp);
        steps++;
        note_best(&cur, &best);
        stale = key(&best) < before ? 0 : stale + 1;
    }
    r->ok = !best.fails;
    r->best = best.fails ? -1 : best.cost;
    r->best_vias = best.vias;
    for (int i = 0; i < r->orders; i++) {
        r->solving += costs[i] >= 0;
        r->atbest += costs[i] >= 0 && costs[i] <= r->best;
        r->within += costs[i] >= 0 && pcb_stars_of(costs[i], r->best) >= 2;
    }
    r->distinct = nhash;
    int freen = 0, used = 0;
    for (int l = 0; l < NL; l++)
        for (int i = 0; i < N; i++) {
            freen += !(B.keep[i] >> l & 1);
            used += best.c.cu[l][i] != 0;
        }
    r->tight = freen ? 100.0 * used / freen : 0;
    if (!verbose) return r->ok;
    printf("level: %s, %d x %d, %d layer%s, %d nets (", B.name[0] ? B.name : "(no name)", B.w, B.h, NL,
           NL > 1 ? "s" : "", nn);
    int th = 0;
    for (int n = 0; n < nn; n++) th += B.width[n] == PCB_THICK;
    printf("%d thick), %d pads; its par: %d with %d vias\n", th, B.npads, B.par, B.par_vias);
    printf("bound (each net alone): %d\n", r->bound);
    if (!r->ok) {
        printf("best: NO SOLUTION found (%d nets left open at best) in %.1f s\n", best.fails, now() - t0);
        if (pic) draw(&best.c);
        return 0;
    }
    printf("best: cost %d (length %d, %d vias): %s, in %.1f s\n", best.cost, best.len, best.vias,
           best.cost <= r->bound ? "proven optimal (the bound)" : "best found", now() - t0);
    printf("      the search: %d naive orders, %ld rip-up steps, %d of %d negotiated routings clean\n", r->orders, steps,
           pfok, pfn);
    if (best.cost > r->bound) printf("      %d over the bound: what the nets cost each other\n", best.cost - r->bound);
    script_of(&best.c, script);
    static pcb_game g;
    g.b = B;
    pcb_begin(&g);
    int replay = pcb_script(&g, script) && pcb_solved(&g) && g.cost == best.cost;
    if (!quiet) printf("script: %s\n", script);
    printf("script replayed: %s\n", replay ? "ok" : "FAILED (a bug in the solver)");
    if (pic) draw(&best.c);
    printf("naive, the text's order: %s", r->greedy_solves ? "solves" : "fails");
    if (r->greedy_solves) printf(", cost %d: %d star%s against the best", r->greedy, pcb_stars_of(r->greedy, r->best),
                                 pcb_stars_of(r->greedy, r->best) > 1 ? "s" : "");
    printf("\nnaive, %s %d orders: %d solve (%.1f%%), %d at the best (%.1f%%), %d within 15%% (2 stars)\n",
           all ? "all" : "a sample of", r->orders, r->solving, 100.0 * r->solving / (r->orders ? r->orders : 1),
           r->atbest, 100.0 * r->atbest / (r->orders ? r->orders : 1), r->within);
    printf("distinct best routings found: %d%s\n", nhash, nhash >= HASHES ? "+" : "");
    printf("tightness: copper on %d of %d free cell-layers (%.1f%%)\n", used, freen, r->tight);
    printf("nets (alone -> in the best):");
    for (int n = 0; n < nn; n++) {
        int c = net_cost(&best.c, n);
        printf(" %c%s %d", 'a' + n, B.width[n] == PCB_THICK ? "(thick)" : "", alone[n]);
        if (c != alone[n]) printf("->%d", c);
    }
    printf("\n");
    return 1;
}

static char filebuf[1 << 16];

int main(int argc, char **argv)
{
    double secs = -1;
    int level = 0, every = 0, pic = 0, quiet = 0;
    const char *text = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-t") && i + 1 < argc) secs = atof(argv[++i]);
        else if (!strcmp(argv[i], "-s") && i + 1 < argc) rng ^= (uint64_t)atoll(argv[++i]) * 2654435761ull;
        else if (!strcmp(argv[i], "-l") && i + 1 < argc) level = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-a")) every = 1;
        else if (!strcmp(argv[i], "-p")) pic = 1;
        else if (!strcmp(argv[i], "-q")) quiet = 1;
        else if (!strcmp(argv[i], "-f") && i + 1 < argc) {
            FILE *f = fopen(argv[++i], "rb");
            if (!f) {
                fprintf(stderr, "cannot read %s\n", argv[i]);
                return 2;
            }
            size_t n = fread(filebuf, 1, sizeof filebuf - 1, f);
            fclose(f);
            size_t k = 0;                   /* newlines go, and the spaces before a '|' */
            for (size_t j = 0; j < n; j++) {
                char ch = filebuf[j];
                if (ch == '\n' || ch == '\r') continue;
                if (ch == '|')
                    while (k && filebuf[k - 1] == ' ') k--;
                filebuf[k++] = ch;
            }
            while (k && filebuf[k - 1] == ' ') k--;
            filebuf[k] = 0;
            text = filebuf;
        } else if (argv[i][0] != '-') text = argv[i];
        else {
            fprintf(stderr, "usage: see the top of tools/pcbroute_solve.c\n");
            return 2;
        }
    }
    report r;
    if (every) {
        if (secs < 0) secs = 3;
        printf("lvl name                 L nets  bound   best  vias    par  pvias greedy  solve%%  best%%  dist tight%%\n");
        for (int i = 0; i < PCB_LEVELS; i++) {
            solve(pcb_levels[i], secs, 0, 0, 1, &r);
            printf("%3d %-20.20s %d %4d %6d %6d %5d %6d %6d %6d %6.1f %6.1f %5d %5.1f%s\n", i + 1, B.name, B.layers,
                   r.nets, r.bound, r.best, r.best_vias, B.par, B.par_vias, r.greedy,
                   100.0 * r.solving / (r.orders ? r.orders : 1), 100.0 * r.atbest / (r.orders ? r.orders : 1),
                   r.distinct, r.tight, r.ok && r.best < B.par ? "  < par!" : r.ok && r.best > B.par ? "  (par lower)" : "");
            fflush(stdout);
        }
        return 0;
    }
    if (secs < 0) secs = 10;
    if (level) {
        if (level < 1 || level > PCB_LEVELS) {
            fprintf(stderr, "no level %d\n", level);
            return 2;
        }
        text = pcb_levels[level - 1];
    }
    if (!text) {
        fprintf(stderr, "usage: see the top of tools/pcbroute_solve.c\n");
        return 2;
    }
    int ok = solve(text, secs, 1, pic, quiet, &r);
    if (level) {
        static pcb_game g;
        pcb_level(&g, level - 1);
        int s = pcb_script(&g, pcb_solutions[level - 1]) && pcb_solved(&g);
        printf("stored solution: %s", s ? "solves" : "does NOT solve");
        if (s) printf(", cost %d with %d vias (par %d with %d)%s", g.cost, g.vias, g.b.par, g.b.par_vias,
                      ok && g.cost > r.best ? ": the solver does better" : ok && g.cost < r.best ? ": better than the solver" : "");
        printf("\n");
    }
    return ok ? 0 : 1;
}
