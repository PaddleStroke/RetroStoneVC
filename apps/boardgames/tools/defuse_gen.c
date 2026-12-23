/*
 * Defuse the Bomb's levels: the authoring tool. The levels are written in tools/defuse_levels.txt (a board as ASCII
 * art, defuse.h; or a spec placed and routed: docs/defuse_rework.md); this reads them, checks each one (the
 * validator: df_parse), asks the solver for its par and looks at it the way a player would meet it (the first moves
 * that blow or lead nowhere, how many first moves start a best way, whether the order of the moves matters, whether
 * the obvious move works, time, the crossings of the layers and the junctions on the board, the design rules:
 * df_design; a fair time before it blows by itself: df_fair, "alone" and "last"), prints that
 * on stderr, and writes src/games/defuse_levels.h (the texts and the pars). The solver checks; it does not design.
 *   gcc -O2 -DDF_NO_LEVELS -Iapps/boardgames/src -o /tmp/dfgen apps/boardgames/tools/defuse_gen.c \
 *       apps/boardgames/src/games/defuse_rules.c \
 *       && /tmp/dfgen apps/boardgames/tools/defuse_levels.txt > apps/boardgames/src/games/defuse_levels.h
 * In the text: a level starts at a line "%%"; '#' lines before its legend are its name and idea (the first one: its
 * name, kept as a comment in the header). A level is a whole board drawn by hand, or a spec: its logic written by
 * hand ("@seed n" in it; df_draw, defuse_rules.c), its board drawn by the router from that seed.
 *   -v                   the best way of each level printed too
 *   -try L n             level L's spec drawn from seeds 1..n, each rated (to choose its seed)
 *   -best n              each spec drawn from seeds 1..n, the tidiest board kept (its seed printed: "best L seed")
 *   -starts L            every first setting of level L's switches and flip-flops, rated (to choose its first state)
 *   -r variant [count]   random play's boards (df_make), rated
 *   -pool                the die tab's pool: > apps/boardgames/src/games/defuse_pool.h
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "games/defuse.h"

static char *slurp(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *b = malloc((size_t)n + 1);
    if (b && fread(b, 1, (size_t)n, f) != (size_t)n) { free(b); b = NULL; }
    if (b) b[n] = 0;
    fclose(f);
    return b;
}

/* how tidy a board looks (the less the better): its trace cells, its bends, vias, junctions and crossings, and the
 * traces that run down the board (against the flow up to the module) */
static float tidy(const df_level *D)
{
    float s = 0;
    for (int y = 0; y < D->h; y++)
        for (int x = 0; x < D->w; x++)
            for (int l = 0; l < D->layers; l++) {
                char c = D->map[l][y][x];
                if (!D->mask[y][x][l]) continue;
                s += 1;
                if (c == '.') s += 1.5f;
                if (c == '*') s += 2;
                if (l == 0 && D->via[y][x] == 1) s += 4;
                if (l == 0 && D->layers == 2 && D->mask[y][x][1] && D->net[y][x][0] != D->net[y][x][1]) s += 1;
            }
    for (int k = 0; k < D->npins; k++) {        /* (an output pin's trace that must turn back down to its sink) */
        const df_pin *q = &D->pin[k];
        if (!q->out || D->p[q->part].role == DF_CABLE) continue;
        for (int j = 0; j < D->npins; j++) {
            const df_pin *t = &D->pin[j];
            if (t->out || t->net != q->net || t->part == D->module) continue;
            if (t->y > q->y) s += 2.0f * (t->y - q->y);
        }
    }
    int low[DF_NETS], high[DF_NETS];            /* (a trace running under all its own pins, or over them: round a
                                                 * part, a U, a tent) */
    for (int k = 0; k < D->nnets; k++) low[k] = -1, high[k] = 99;
    for (int k = 0; k < D->npins; k++) {
        if (D->pin[k].y > low[D->pin[k].net]) low[D->pin[k].net] = D->pin[k].y;
        if (D->pin[k].y < high[D->pin[k].net]) high[D->pin[k].net] = D->pin[k].y;
    }
    for (int i = 0; i < D->nparts; i++)         /* (the detonator's pad: a terminal of its net) */
        if (D->p[i].role == DF_DET && D->p[i].y < high[D->p[i].in[0]]) high[D->p[i].in[0]] = D->p[i].y;
    for (int y = 0; y < D->h; y++)
        for (int x = 0; x < D->w; x++)
            for (int l = 0; l < D->layers; l++) {
                char c = D->map[l][y][x];
                if (D->mask[y][x][l] && c >= '1' && c <= '9') {   /* (a cable's pad: a terminal of its net) */
                    int n = D->net[y][x][l];
                    if (y > low[n]) low[n] = y;
                    if (y < high[n]) high[n] = y;
                }
            }
    for (int y = 0; y < D->h; y++)
        for (int x = 0; x < D->w; x++)
            for (int l = 0; l < D->layers; l++)
                if (D->mask[y][x][l] && D->net[y][x][l] != DF_NONE && low[D->net[y][x][l]] >= 0 &&
                    (y > low[D->net[y][x][l]] || y < high[D->net[y][x][l]]))
                    s += 3;
    for (int i = 0; i < D->ncut; i++) {         /* (the cables: crossing each other, or over a part's body) */
        const df_cablegeo *g = &D->cg[i];
        for (int j = i + 1; j < D->ncut; j++) {
            const df_cablegeo *h = &D->cg[j];
            long d1 = (long)(g->bx - g->ax) * (h->ay - g->ay) - (long)(g->by - g->ay) * (h->ax - g->ax),
                 d2 = (long)(g->bx - g->ax) * (h->by - g->ay) - (long)(g->by - g->ay) * (h->bx - g->ax),
                 d3 = (long)(h->bx - h->ax) * (g->ay - h->ay) - (long)(h->by - h->ay) * (g->ax - h->ax),
                 d4 = (long)(h->bx - h->ax) * (g->by - h->ay) - (long)(h->by - h->ay) * (g->bx - h->ax);
            if (((d1 > 0) != (d2 > 0)) && ((d3 > 0) != (d4 > 0))) s += 12;
        }
        for (int q = 1; q < 12; q++) {
            float u = q / 12.0f, fx = g->ax + (g->bx - g->ax) * u + 0.5f, fy = g->ay + (g->by - g->ay) * u + 0.5f;
            for (int k = 0; k < D->nparts; k++) {
                const df_part *p = &D->p[k];
                if (p->role == DF_CABLE || p->role == DF_DET || p->role == DF_MODULE) continue;
                if (fx > p->x && fx < p->x + p->w && fy > p->y && fy < p->y + p->h) s += 2;
            }
        }
    }
    return s;
}

static void c_string(FILE *o, const char *s)
{
    while (*s) {
        const char *e = strchr(s, '\n');
        int n = e ? (int)(e - s) : (int)strlen(s);
        while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\r')) n--;
        fputs("    \"", o);
        for (int i = 0; i < n; i++) {
            if (s[i] == '\\' || s[i] == '"') fputc('\\', o);
            fputc(s[i], o);
        }
        fputs(e ? "\\n\"\n" : "\"\n", o);
        if (!e) break;
        s = e + 1;
    }
}

int main(int argc, char **argv)
{
    int verbose = 0;
    const char *path = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-v")) verbose = 1;
        else if (!strcmp(argv[i], "-try")) i += 2;
        else if (!strcmp(argv[i], "-best")) i += 1;
        else if (!strcmp(argv[i], "-starts")) i += 1;
        else path = argv[i];
    }
    if (argc >= 2 && !strcmp(argv[1], "-pool")) {   /* the die tab's pool: src/games/defuse_pool.h */
        printf("/* Defuse the Bomb's boards for random play (the die tab): made by the generator (df_make, defuse_rules.c)\n"
               " * and written here by tools/defuse_gen.c -pool (do not edit). By difficulty; then their pars. */\n");
        static int pars[DF_RANDOM][DF_POOL];
        printf("const char *const df_pool[DF_RANDOM][DF_POOL] = {\n");
        for (int v = 0; v < DF_RANDOM; v++) {
            printf("    {\n");
            uint32_t seed = 1;
            for (int k = 0; k < DF_POOL; k++) {
                static char txt[4096];
                int par = 0;
                while (!df_make(seed++ * 7919u + (uint32_t)v * 104729u, v, txt, sizeof txt, &par)) {}
                pars[v][k] = par;
                c_string(stdout, txt);
                printf("    ,\n");
                fprintf(stderr, "pool %d: %d/%d (par %d)\r", v, k + 1, DF_POOL, par);
            }
            printf("    },\n");
            fprintf(stderr, "\n");
        }
        printf("};\n\nconst uint8_t df_pool_pars[DF_RANDOM][DF_POOL] = {\n");
        for (int v = 0; v < DF_RANDOM; v++) {
            printf("    {");
            for (int k = 0; k < DF_POOL; k++) printf("%s%d", k ? ", " : "", pars[v][k]);
            printf("},\n");
        }
        printf("};\n");
        return 0;
    }
    if (argc >= 3 && !strcmp(argv[1], "-r")) {  /* random play's boards: "-r variant [count]" */
        int v = atoi(argv[2]), n = argc > 3 ? atoi(argv[3]) : 3;
        for (int k = 1; k <= n; k++) {
            static char txt[4096];
            static df_level D;
            int par;
            if (!df_make((uint32_t)k * 7777u, v, txt, sizeof txt, &par)) { printf("seed %d: none\n", k); continue; }
            df_parse(txt, &D, NULL, 0);
            df_state s = df_start(&D);
            df_rating r;
            df_rate(&D, &s, &r);
            printf("%%%% seed %d: par %d, traps %d+%d, right %d/%d, greedy %s, crossings %d, junctions %d\n%s\n",
                   k, par, r.lose_first, r.dead_first, r.nsol, r.moves_first, r.greedy_ok ? "ok" : "wrong", r.crossings,
                   r.junctions, txt);
        }
        return 0;
    }
    char *all = path ? slurp(path) : NULL;
    if (!all) { fprintf(stderr, "usage: dfgen [-v] defuse_levels.txt\n"); return 2; }
    static char *lv[DF_LEVELS];
    int n = -1;
    for (char *s = all; *s;) {                  /* (a level: the lines after its "%%", up to the next one) */
        char *e = strchr(s, '\n');
        size_t len = e ? (size_t)(e - s) + 1 : strlen(s);
        if (!strncmp(s, "%%", 2)) {
            if (n + 1 >= DF_LEVELS) break;
            lv[++n] = calloc(1, 4096);
        } else if (n >= 0 && strlen(lv[n]) + len < 4095) {
            strncat(lv[n], s, len);
        }
        s += len;
    }
    n++;
    for (int i = 0; i < n; i++) {               /* (no blank lines at its end, nor '\r') */
        char *t = lv[i], *w = t;
        for (char *r = t; *r; r++)
            if (*r != '\r') *w++ = *r;
        *w = 0;
        int k = (int)strlen(t);
        while (k > 0 && (t[k - 1] == '\n' || t[k - 1] == ' ')) t[--k] = 0;
    }
    /* drafts: a level written as a spec ("@seed n" in it) is drawn by the router from that seed; "-try level count"
     * shows that many seeds' boards for it */
    int try_level = -1, try_count = 0, best = 0;
    for (int i = 1; i + 2 < argc; i++)
        if (!strcmp(argv[i], "-try")) try_level = atoi(argv[i + 1]) - 1, try_count = atoi(argv[i + 2]);
    for (int i = 1; i + 1 < argc; i++)
        if (!strcmp(argv[i], "-best")) best = atoi(argv[i + 1]);
    int only = try_level;
    for (int i = 1; i + 1 < argc; i++)
        if (!strcmp(argv[i], "-starts")) only = atoi(argv[i + 1]) - 1;
    for (int i = 0; i < n; i++) {
        char *at = strstr(lv[i], "@seed");
        if (!at || (only >= 0 && i != only)) continue;
        int seed = atoi(at + 5), first = seed, last = seed, best_seed = -1;
        float best_score = 1e9f;
        char *best_txt = NULL;
        if (i == try_level) first = 1, last = try_count;
        else if (best) first = 1, last = best;
        for (int sd = first; sd <= last; sd++) {
            static char txt[4096], err[160];
            if (!df_draw(lv[i], (uint32_t)sd, txt, sizeof txt, err, sizeof err)) {
                fprintf(stderr, "level %d seed %d: %s\n", i + 1, sd, err);
                continue;
            }
            char *keep = calloc(1, 8192);
            for (char *s = lv[i]; *s;) {        /* (its '#' lines, then the board drawn) */
                char *e = strchr(s, '\n');
                size_t len = e ? (size_t)(e - s) + 1 : strlen(s);
                if (*s == '#') strncat(keep, s, len);
                s += len;
            }
            strcat(keep, txt);
            int k = (int)strlen(keep);
            while (k > 0 && keep[k - 1] == '\n') keep[--k] = 0;
            if (i == try_level) {
                static df_level D;
                df_rating r;
                if (df_parse(keep, &D, err, sizeof err)) {
                    df_state s0 = df_start(&D);
                    df_rate(&D, &s0, &r);
                    fprintf(stderr, "---- level %d, seed %d: par %d, traps %d+%d, right %d/%d, greedy %s, crossings %d, "
                            "junctions %d, vias %d, cells %d, score %.1f, size %dx%d\n%s\n", i + 1, sd, r.par,
                            r.lose_first, r.dead_first, r.nsol, r.moves_first, r.greedy_ok ? "ok" : "wrong", r.crossings,
                            r.junctions, r.vias, r.cells, tidy(&D), D.w, D.h, txt);
                } else {
                    fprintf(stderr, "level %d seed %d: read back: %s\n", i + 1, sd, err);
                }
                free(keep);
                continue;
            }
            if (first == last) { lv[i] = keep; break; }
            static df_level D;               /* (-best: the tidiest board of the seeds) */
            if (!df_parse(keep, &D, err, sizeof err)) { free(keep); continue; }
            float sc = tidy(&D);
            if (sc < best_score) { best_score = sc; best_seed = sd; free(best_txt); best_txt = keep; }
            else free(keep);
        }
        if (best_txt) {
            lv[i] = best_txt;
            fprintf(stderr, "best %d %d %.1f\n", i + 1, best_seed, best_score);
        }
    }
    if (try_level >= 0) return 0;
    /* "-starts level": every setting of that level's switches and flip-flops, rated (the spec's letters in its
     * order: the board's a, b, c... are the spec's parts in that order) */
    for (int i = 1; i + 1 < argc; i++) {
        if (strcmp(argv[i], "-starts")) continue;
        int L = atoi(argv[i + 1]) - 1;
        static df_level D;
        char err[160];
        if (L < 0 || L >= n || !df_parse(lv[L], &D, err, sizeof err)) { fprintf(stderr, "level %d: %s\n", L + 1, err); return 1; }
        df_state s0 = df_start(&D);
        for (int sw = 0; sw < 1 << D.nsw; sw++)
            for (int ff = 0; ff < 1 << D.nff; ff++) {
                df_state s = s0;
                s.sw = (uint8_t)sw;
                s.ff = (uint8_t)ff;
                df_rating r;
                if (df_rate(&D, &s, &r) != 1) continue;
                printf("par %d ticks %2d traps %d+%d right %d/%d orders %d/%d greedy %s timing %s :", r.par, r.ticks,
                       r.lose_first, r.dead_first, r.nsol, r.moves_first, r.ways, r.orders, r.greedy_ok ? "ok" : "no",
                       r.timing ? "yes" : "-");
                for (int k = 0; k < D.nsw; k++) printf(" %c=%d", D.p[D.sw[k]].letter, sw >> k & 1);
                for (int k = 0; k < D.nff; k++) printf(" %c=%d", D.p[D.ff[k]].letter, ff >> k & 1);
                printf("\n");
            }
        return 0;
    }
    int bad = 0, pars[DF_LEVELS] = {0};
    fprintf(stderr, "%-4s %-28s %3s %3s %4s %5s %4s %5s %3s %3s %4s %4s %5s %5s %4s\n", "lvl", "name", "par", "sec", "trap",
            "right", "ord", "greed", "tim", "via", "cros", "junc", "board", "alone", "last");
    for (int i = 0; i < n; i++) {
        static df_level D;
        char err[160], name[64] = "";
        const char *h = strchr(lv[i], '#');
        if (h && (h == lv[i] || h[-1] == '\n')) {
            int k = 0;
            for (h++; *h == ' '; h++) {}
            while (*h && *h != '\n' && k < 27) name[k++] = *h++;
            name[k] = 0;
        }
        if (!df_parse(lv[i], &D, err, sizeof err)) {
            fprintf(stderr, "%-4d %-28s BAD: %s\n", i + 1, name, err);
            bad++;
            continue;
        }
        if (!df_design(&D, err, sizeof err)) {
            fprintf(stderr, "%-4d %-28s BAD: %s\n", i + 1, name, err);
            bad++;
            continue;
        }
        df_state s = df_start(&D);
        df_rating r;
        if (df_rate(&D, &s, &r) != 1) {
            df_values v;
            df_eval(&D, &s, NULL, 0, &v);
            fprintf(stderr, "%-4d %-28s NO PUZZLE (%s)\n", i + 1, name, v.det ? "blows at once" : v.win ? "won at once" : "no way");
            bad++;
            continue;
        }
        pars[i] = r.par;
        int alone, last, ok = df_fair(&D, &alone, &last);
        fprintf(stderr, "%-4d %-28s %3d %3d %2d+%-2d %2d/%-2d %2d/%-2d %5s %3s %3d %4d %4d %2dx%d %5d %4d%s\n", i + 1, name, r.par,
                r.ticks, r.lose_first, r.dead_first, r.nsol, r.moves_first, r.ways, r.orders, r.greedy_ok ? "yes" : "no",
                r.timing ? (r.deadline ? "dl" : "yes") : "-", r.vias, r.crossings, r.junctions, D.w, D.h,
                alone, last, ok ? "" : " BAD: too soon");
        bad += !ok;
        if (verbose) {
            df_move m;
            df_game G;
            df_load(&G, &D, -1, r.par);
            fprintf(stderr, "     way:");
            for (int k = 0; k < 60 && !G.over && df_solve(&G.D, &G.s, &m, NULL) >= 0; k++) {
                if (m.kind == DF_MWAIT) { df_pass(&G); fprintf(stderr, " w"); }
                else { df_play(&G, m); fprintf(stderr, " %c%d", m.kind == DF_MFLIP ? 's' : 'c', m.idx + 1); }
            }
            fprintf(stderr, "\n");
        }
    }
    printf("/* Defuse the Bomb's levels: drawn by hand in tools/defuse_levels.txt, written here by tools/defuse_gen.c (do\n"
           " * not edit: edit the text and run the tool). Each one: its legend and its board (defuse.h); then the pars\n"
           " * (the solver's). */\n");
    printf("const char *const df_levels[DF_LEVELS] = {\n");
    for (int i = 0; i < n; i++) {
        printf("    /* %d */\n", i + 1);
        c_string(stdout, lv[i]);
        printf("    ,\n");
    }
    printf("};\n\nconst uint8_t df_pars[DF_LEVELS] = {");
    for (int i = 0; i < n; i++) printf("%s%d", !i ? "\n    " : i % 20 ? ", " : ",\n    ", pars[i]);
    printf(",\n};\n");
    fprintf(stderr, "%d levels, %d bad\n", n, bad);
    return bad ? 1 : 0;
}
