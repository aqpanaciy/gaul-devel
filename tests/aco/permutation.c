/* SPDX-License-Identifier: GPL-2.0-or-later */
/* GAUL generational evolution with permutation crossovers and inversion. */
#include "tsp.h"
#include <string.h>

typedef struct {
    ga_mt19937 *rng;
    int (*g)[LIMIT];
    int n, greedy;
    result *out;
    enum crossover op;
} context;

static context *run(population *p)
{
    return ga_population_get_data(p);
}

static int *genes(entity *e)
{
    return e->chromosome[0];
}

static boolean seed_route(population *p, entity *e)
{
    context *c = run(p);
    int *a = genes(e), i;
    if (c->greedy) {
        int seen[LIMIT] = {0};
        a[0] = draw(c->rng, c->n);
        for (i = 1; i < c->n; ++i) {
            seen[a[i-1]] = 1;
            a[i] = nearest(c->g, c->n, c->rng, a[i-1], seen);
            /* Finish the permutation even at a dead end. */
            if (a[i] < 0) {
                int v = 0;
                while (seen[v]) ++v;
                a[i] = v;
            }
        }
    } else {
        for (i = 0; i < c->n; ++i) a[i] = i;
        for (i = c->n - 1; i > 0; --i) {
            int j = draw(c->rng, i + 1), tmp = a[i];
            a[i] = a[j];
            a[j] = tmp;
        }
    }
    return TRUE;
}

static boolean score_route(population *p, entity *e)
{
    context *c = run(p);
    e->fitness = -assess(c->g, c->n, genes(e), c->out);
    return TRUE;
}

static entity *tournament(population *p, entity *exclude)
{
    int k;
    entity *winner = NULL;
    for (k = 0; k < 2; ++k) {
        entity *e;
        do {
            e = p->entity_iarray[draw(run(p)->rng, p->orig_size)];
        } while (e == exclude);
        if (!winner || e->fitness > winner->fitness) winner = e;
    }
    return winner;
}

static boolean pair(population *p, entity **a, entity **b)
{
    if (p->select_state++ >= 12) return TRUE;
    *a = tournament(p, NULL);
    *b = tournament(p, *a);
    return FALSE;
}

static boolean single(population *p, entity **a)
{
    if (p->select_state++ >= 8) return TRUE;
    *a = tournament(p, NULL);
    return FALSE;
}

static void cuts(context *c, int *lo, int *hi)
{
    int a = draw(c->rng, c->n), b = draw(c->rng, c->n - 1);
    if (b >= a) ++b;
    *lo = a < b ? a : b;
    *hi = a < b ? b : a;
}

/* Preserve the inclusive segment, filling cyclically from the second parent. */
static void order(int *child, const int *a, const int *b, int n, int lo, int hi)
{
    int used[LIMIT] = {0}, i, pos = hi + 1;
    for (i = lo; i <= hi; ++i) {
        child[i] = a[i];
        used[a[i]] = 1;
    }
    for (i = 0; i < n; ++i) {
        int v = b[(hi + 1 + i) % n];
        if (!used[v]) child[pos++ % n] = v;
    }
}

/* Keep a[lo..hi]. Resolve each outside conflict through the mapping
 * from the copied segment to the replaced segment. */
static void mapped(int *child, const int *a, const int *b, int n, int lo, int hi)
{
    int map[LIMIT] = {0}, i;
    for (i = lo; i <= hi; ++i) {
        child[i] = a[i];
        map[a[i]] = b[i] + 1;
    }
    for (i = 0; i < n; ++i) {
        int v = b[i];
        if (i >= lo && i <= hi) continue;
        while (map[v]) v = map[v] - 1;
        child[i] = v;
    }
}

/* Alternate entire position cycles, starting with the lowest unused index. */
static void cycles(int *x, int *y, const int *a, const int *b, int n)
{
    int pos[LIMIT], seen[LIMIT] = {0}, swap = 0, i;
    for (i = 0; i < n; ++i) pos[a[i]] = i;
    for (i = 0; i < n; ++i) {
        int j = i;
        if (seen[i]) continue;
        do {
            x[j] = swap ? b[j] : a[j];
            y[j] = swap ? a[j] : b[j];
            seen[j] = 1;
            j = pos[b[j]];
        } while (j != i);
        swap = !swap;
    }
}

typedef struct { int size, vertex[4]; } neighbours;

static void add_cycle(neighbours *adj, const int *path, int n)
{
    int i, j;
    for (i = 0; i < n; ++i) {
        int u = path[i], v = path[(i + 1) % n];
        for (j = 0; j < adj[u].size; ++j)
            if (adj[u].vertex[j] == v) break;
        if (j == adj[u].size) {
            adj[u].vertex[adj[u].size++] = v;
            adj[v].vertex[adj[v].size++] = u;
        }
    }
}

/* Classic undirected ERX. Each tour contributes two neighbours per city.
 * Remove the current city before comparing residual degrees. */
static void edges(int *child, const int *a, const int *b, int n, ga_mt19937 *rng)
{
    neighbours adj[LIMIT] = {0};
    int left[LIMIT], index[LIMIT], i, u = a[0];
    add_cycle(adj, a, n);
    add_cycle(adj, b, n);
    for (i = 0; i < n; ++i) left[i] = index[i] = i;
    for (i = 0; i < n; ++i) {
        int candidates[4], count = 0, least = 5, j;
        child[i] = u;
        if (i == n - 1) break;
        left[index[u]] = left[n - i - 1];
        index[left[index[u]]] = index[u];
        for (j = 0; j < adj[u].size; ++j) {
            int v = adj[u].vertex[j], k;
            neighbours *row = &adj[v];
            for (k = 0; k < row->size && row->vertex[k] != u; ++k) {}
            if (k == row->size) die("Asymmetric ERX neighbourhood");
            row->vertex[k] = row->vertex[--row->size];
            if (row->size < least) {
                least = row->size;
                count = 0;
            }
            if (row->size == least) candidates[count++] = v;
        }
        if (!count) u = left[draw(rng, n - i - 1)];
        else u = candidates[count == 1 ? 0 : draw(rng, count)];
    }
}

static void reverse_segment(int *a, int lo, int hi)
{
    while (lo < hi) {
        int tmp = a[lo];
        a[lo++] = a[hi];
        a[hi--] = tmp;
    }
}

static void invert(population *p, entity *parent, entity *child)
{
    int lo, hi;
    cuts(run(p), &lo, &hi);
    memcpy(genes(child), genes(parent), run(p)->n * sizeof(int));
    reverse_segment(genes(child), lo, hi);
}

static void cross(population *p, entity *a, entity *b, entity *x, entity *y)
{
    int lo, hi;
    context *c = run(p);
    switch (c->op) {
    case OX:
        cuts(c, &lo, &hi);
        order(genes(x), genes(a), genes(b), c->n, lo, hi);
        order(genes(y), genes(b), genes(a), c->n, lo, hi);
        break;
    case PMX:
        cuts(c, &lo, &hi);
        mapped(genes(x), genes(a), genes(b), c->n, lo, hi);
        mapped(genes(y), genes(b), genes(a), c->n, lo, hi);
        break;
    case CX:
        cycles(genes(x), genes(y), genes(a), genes(b), c->n);
        break;
    case ERX:
        edges(genes(x), genes(a), genes(b), c->n, c->rng);
        edges(genes(y), genes(b), genes(a), c->n, c->rng);
        break;
    }
}

static void check_route(const int *path, int n)
{
    int i, seen[LIMIT] = {0};
    for (i = 0; i < n; ++i) {
        if (path[i] < 0 || path[i] >= n || seen[path[i]])
            die("Invalid permutation");
        seen[path[i]] = 1;
    }
}

/* Reconstruct degrees independently of the packed ERX neighbour lists. */
static void check_edges(const int *path, const int *a, const int *b, int n)
{
    unsigned char linked[LIMIT][LIMIT] = {0};
    int degree[LIMIT] = {0}, seen[LIMIT] = {0}, i, j;
    check_route(path, n);
    if (path[0] != a[0]) die("Wrong ERX start");
    for (i = 0; i < n; ++i) {
        int next = (i + 1) % n;
        linked[a[i]][a[next]] = linked[a[next]][a[i]] = 1;
        linked[b[i]][b[next]] = linked[b[next]][b[i]] = 1;
    }
    for (i = 0; i < n; ++i)
        for (j = 0; j < n; ++j) degree[i] += linked[i][j];
    for (i = 0; i < n - 1; ++i) {
        int u = path[i], v = path[i + 1], least = 5;
        seen[u] = 1;
        for (j = 0; j < n; ++j) {
            if (seen[j] || !linked[u][j]) continue;
            if (--degree[j] < least) least = degree[j];
        }
        if (least < 5 && (!linked[u][v] || degree[v] != least))
            die("ERX missed a minimum-degree neighbour");
    }
}

static void check_operators(void)
{
    int a[LIMIT], b[LIMIT], x[LIMIT], y[LIMIT], n, i, j;
    ga_mt19937 *rng = ga_mt19937_create(73);
    if (!rng) die("MT19937 allocation failed");
    for (n = 3; n <= LIMIT; ++n) {
        for (i = 0; i < n; ++i) a[i] = b[i] = i;
        edges(x, a, b, n, rng);
        check_route(x, n);
        for (i = 0; i < n; ++i) {
            int delta = (x[(i+1) % n] + n - x[i]) % n;
            if (delta != 1 && delta != n-1) die("ERX lost identical parent edge");
        }
        for (j = 0; j < 32; ++j) {
            int lo = draw(rng, n-1), hi = lo + 1 + draw(rng, n-lo-1);
            for (i = n-1; i > 0; --i) {
                int k = draw(rng, i+1), tmp = b[i];
                b[i] = b[k];
                b[k] = tmp;
            }
            mapped(x, a, b, n, lo, hi);
            order(y, a, b, n, lo, hi);
            check_route(x, n);
            check_route(y, n);
            for (i = lo; i <= hi; ++i)
                if (x[i] != a[i] || y[i] != a[i]) die("Segment lost");
            cycles(x, y, a, b, n);
            check_route(x, n);
            check_route(y, n);
            for (i = 0; i < n; ++i)
                if (!((x[i] == a[i] && y[i] == b[i]) ||
                      (x[i] == b[i] && y[i] == a[i]))) die("CX lost position");
            edges(x, a, b, n, rng);
            check_edges(x, a, b, n);
        }
    }
    ga_mt19937_destroy(rng);
}

void permutation_checks(void)
{
    int a[] = {0,1,2,3,4,5}, b[] = {2,5,0,4,3,1}, child[6];
    int expected[] = {0,4,2,3,1,5};
    int other[6], pmx[] = {0,5,2,3,4,1};
    int cx[] = {0,5,2,3,4,1}, cy[] = {2,1,0,4,3,5};
    int chain[] = {1,2,3,4,5,0}, resolved[] = {4,1,2,3,5,0};
    check_operators();
    mapped(child, a, chain, 6, 1, 3);
    if (memcmp(child, resolved, sizeof child)) die("Invalid PMX chain");
    mapped(child, a, b, 6, 2, 3);
    if (memcmp(child, pmx, sizeof child)) die("Invalid PMX");
    cycles(child, other, a, b, 6);
    if (memcmp(child, cx, sizeof child) || memcmp(other, cy, sizeof other))
        die("Invalid cycle crossover");
    order(child, a, b, 6, 2, 3);
    if (memcmp(child, expected, sizeof child)) die("Invalid order crossover");
    reverse_segment(child, 0, 5);
    if (child[0] != 5 || child[5] != 0) die("Invalid inversion");
    reverse_segment(child, 0, 5);
    if (memcmp(child, expected, sizeof child)) die("Inversion did not round-trip");
}

static boolean keep_running(int generation, population *p)
{
    (void)generation;
    return run(p)->out->timing->count < TSP_DEADLINES;
}

void genetic(graph g, int n, uint32_t seed, int greedy, enum crossover op,
             result *r, timeline *timing, ga_mt19937 *local)
{
    context c = {ga_mt19937_create(seed), g, n, greedy, r, op};
    population *p;
    if (!c.rng) die("MT19937 allocation failed");
    memset(r, 0, sizeof *r);
    r->best.cost = -1;
    r->timing = timing;
    r->local = local;
    p = ga_genesis_integer(POP, 1, n, timing ? keep_running : NULL,
                           NULL, NULL, NULL, score_route,
                           seed_route, NULL, single, pair, invert, cross, NULL, &c);
    if (!p) die("Population allocation failed");
    ga_population_set_parameters(p, GA_SCHEME_DARWIN, GA_ELITISM_PARENTS_SURVIVE,
                                 0.75, 0.25, 0);
    ga_evolution(p, timing ? 1000000 : TRIAL / POP - 1);
    if (!timing && r->evaluations != TRIAL) die("Incorrect GA evaluation budget");
    ga_extinction(p);
    ga_mt19937_destroy(c.rng);
}
